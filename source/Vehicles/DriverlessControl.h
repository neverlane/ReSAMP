#pragma once

#include "../Core/Timer.h"

class CVehicle;

// the pedals and the steering of the STATUS_PHYSICS vehicles, those no player drives
class CDriverlessControl
{
public:
    // a parked car's, or a blown up plane's or heli's
    enum
    {
        MISSION_NONE,
        MISSION_PLANE_CRASH_AND_BURN,
        MISSION_HELI_CRASH_AND_BURN,
    };
    // the numbers are the scripts' (SET_CAR_TEMP_ACTION), the missing ones were the traffic's
    enum
    {
        TEMPACT_NONE = 0,
        TEMPACT_WAIT = 1,
        TEMPACT_REVERSE = 3,
        TEMPACT_HANDBRAKESTRAIGHT = 6,
        TEMPACT_REVERSE_LEFT = 13,
        TEMPACT_REVERSE_RIGHT = 14,
    };
    int8 Mission = MISSION_NONE;
    int8 TempAction = TEMPACT_NONE;
    uint32 TempActionFinish = 0;
    bool bWaitForValidNodes = false;

    void SetTempAction(int8 action, uint32 time)
    {
        TempAction = action;
        TempActionFinish = CTimer::GetTimeInMilliseconds() + time;
    }

    static void Process(CVehicle* pVehicle);

private:
    static void SteerForMission(CVehicle* pVehicle, float* pGasPedal, float* pBrakePedal, bool* pHandBrake);
    static float FindMaxSteerAngle(CVehicle* pVehicle);
};
