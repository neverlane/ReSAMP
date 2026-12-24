#pragma once

#include "../Core/_types.h"

typedef struct
{
    float fMaxVelocity;
    float fChangeUpVelocity;
    float fChangeDownVelocity;
} tGearRatio;

// cTransmission::m_GearRatio's size: reverse (gear 0) and up to five forward gears
#define NUM_GEAR_RATIOS 6

class cTransmission
{
private:
    tGearRatio m_GearRatio[NUM_GEAR_RATIOS];

public:
    char m_nDriveType;
    char m_nEngineType;
    uint8 m_nNumberOfGears;
    uint32 m_nFlags;
    float m_fEngineAcceleration;
    float m_fEngineInertia;
    float m_fMaxVelocity;
    float m_fMaxFlatVelocity;
    float m_fMaxReverseVelocity;
    cTransmission();
    void InitGearRatios();
    float CalculateDriveAcceleration(const float& fThrottleSetting, uint8& nCurrentGear, float& fGearChangeCount, const float& v, float* pEngineRevs, float* pEngineForce,
                                     uint8 nDriveWheelsOnGround, uint8 nFasterCheat);
    float GetGearMaxVel(uint8 Gear)
    {
        return m_GearRatio[Gear].fMaxVelocity;
    }
    float GetGearChangeUpVel(uint8 Gear)
    {
        return m_GearRatio[Gear].fChangeUpVelocity;
    }
    float GetGearChangeDownVel(uint8 Gear)
    {
        return m_GearRatio[Gear].fChangeDownVelocity;
    }
};
