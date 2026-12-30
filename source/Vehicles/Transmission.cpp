#include "Transmission.h"

#include "../Core/Maths/Maths.h"
#include "../Core/Timer.h"
#include "HandlingMgr.h"

#include <stdio.h>
#include <string.h>

static const float TRANSMISSION_FREE_ACCELERATION = 0.1f;
static const float TRANSMISSION_SMOOTHER_FRAC = 0.85f;
static const float TRANSMISSION_AI_CHEAT_MULT = 1.2f;
static const float TRANSMISSION_NITROS_MULT = 2.0f;
static const float TRANSMISSION_AI_CHEAT_INERTIA_MULT = 0.75f;
static const float TRANSMISSION_NITROS_INERTIA_MULT = 0.5f;

// where between two gears' top speeds the box changes down and up
const float CHANGE_DOWN_RATIO = 0.42f;
const float CHANGE_UP_RATIO = 0.6667f;

cTransmission::cTransmission() {}

void cTransmission::InitGearRatios()
{
    float fIntermediate = 0.0f;
    static tGearRatio* pGearRatio1 = NULL;
    static tGearRatio* pGearRatio0 = NULL;

    memset(m_GearRatio, 0, sizeof(m_GearRatio));

    float fGearFraction = 1.0f / (float)m_nNumberOfGears;

    static const float FIRST_GEAR_EXTRA_VEL = 0.5f;
    float fVelocityLostToFirstGear = FIRST_GEAR_EXTRA_VEL * m_fMaxVelocity * fGearFraction;
    float fMaxVelocityForGears = m_fMaxVelocity - fVelocityLostToFirstGear;

    for (uint8 i = 1; i <= m_nNumberOfGears; i++)
    {
        pGearRatio1 = &m_GearRatio[i];
        pGearRatio0 = &m_GearRatio[i - 1];

        pGearRatio1->fMaxVelocity = i * fMaxVelocityForGears * fGearFraction + fVelocityLostToFirstGear;

        fIntermediate = pGearRatio1->fMaxVelocity - pGearRatio0->fMaxVelocity;

        if (i < m_nNumberOfGears)
        {
            m_GearRatio[i + 1].fChangeDownVelocity = pGearRatio0->fMaxVelocity + fIntermediate * CHANGE_DOWN_RATIO;
            pGearRatio1->fChangeUpVelocity = pGearRatio0->fMaxVelocity + fIntermediate * CHANGE_UP_RATIO;
        }
        else
        {
            pGearRatio1->fChangeUpVelocity = m_fMaxVelocity;
        }
    }

    m_GearRatio[0].fMaxVelocity = m_fMaxReverseVelocity;
    m_GearRatio[0].fChangeUpVelocity = -0.01f;
    m_GearRatio[0].fChangeDownVelocity = m_fMaxReverseVelocity;

    m_GearRatio[1].fChangeDownVelocity = -0.01f;
}

float cTransmission::CalculateDriveAcceleration(const float& fThrottleSetting, uint8& nCurrentGear, float& fGearChangeCount, const float& v, float* pEngineRevs,
                                                float* pEngineForce, uint8 nDriveWheelsOnGround, uint8 nFasterCheat)
{
    static float fAcceleration = 0.0f;
    static float fCheat = 0.0f;
    static float fVelocity = 0.0f;

    fVelocity = v;

    if (fVelocity < m_fMaxReverseVelocity)
        return 0.0f;

    if (fVelocity > m_fMaxVelocity)
        return 0.0f;

    if (fVelocity > m_GearRatio[nCurrentGear].fChangeUpVelocity)
    {
        if (nCurrentGear != 0 || fThrottleSetting > 0.0f)
        {
            nCurrentGear++;
            return CalculateDriveAcceleration(fThrottleSetting, nCurrentGear, fGearChangeCount, fVelocity, NULL, NULL, 0, 0);
        }
    }
    else if (fVelocity < m_GearRatio[nCurrentGear].fChangeDownVelocity && nCurrentGear > 0)
    {
        if (nCurrentGear != 1 || fThrottleSetting < 0.0f)
        {
            nCurrentGear--;
            return CalculateDriveAcceleration(fThrottleSetting, nCurrentGear, fGearChangeCount, fVelocity, NULL, NULL, 0, 0);
        }
    }

    float fMult, fScale;
    if (m_nNumberOfGears == 1)
    {
        fMult = 1.0f;
        fScale = 1.0f;
    }
    else if (nCurrentGear < 1)
    {
        fMult = 1.0f;
        fScale = 4.5f;
    }
    else
    {
        fMult = 1.0 - (nCurrentGear - 1.0f) / (m_nNumberOfGears - 1.0f);
        if (m_nFlags & HF_1GEAR_BOOST)
            fScale = 1.0f + 5.0f * fMult * fMult;
        else if (m_nFlags & HF_2GEAR_BOOST)
            fScale = 1.0f + 4.0f * fMult * fMult;
        else
            fScale = 1.0f + 3.0f * fMult * fMult;
        fMult = 1.0f;
    }

    fCheat = 1.0f;
    if (nFasterCheat == 1)
        fCheat = TRANSMISSION_AI_CHEAT_MULT;
    else if (nFasterCheat == 2)
        fMult = TRANSMISSION_NITROS_MULT;

    float fVal;
    fAcceleration = fCheat * m_fEngineAcceleration;
    fAcceleration *= fScale;
    fAcceleration *= fMult;
    fAcceleration *= 0.4f;
    fAcceleration *= fThrottleSetting;
    fAcceleration *= CTimer::GetTimeStep();

    if (pEngineRevs && pEngineForce)
    {
        float fNewRevs;

        if (!nDriveWheelsOnGround)
        {
            fVal = CMaths::Abs(fThrottleSetting) / m_fEngineInertia * CTimer::GetTimeStep() * TRANSMISSION_FREE_ACCELERATION + *pEngineRevs;
            *pEngineRevs = MIN(1.0f, fVal);
            *pEngineForce = 0.1f;
        }
        else
        {
            float fTempCalc;

            if (nCurrentGear == 0)
            {
                fTempCalc = (1.0f - CHANGE_UP_RATIO) * (m_fMaxVelocity / m_nNumberOfGears);
                fNewRevs = (fTempCalc - fVelocity) / (fTempCalc - m_GearRatio[nCurrentGear].fChangeDownVelocity);
            }
            else if (nCurrentGear == 1)
            {
                fTempCalc = (1.0f - CHANGE_UP_RATIO) * (m_fMaxVelocity / m_nNumberOfGears);
                fNewRevs = (fVelocity + fTempCalc) / (m_GearRatio[nCurrentGear].fChangeUpVelocity + fTempCalc);
            }
            else
            {
                fNewRevs =
                    (fVelocity - m_GearRatio[nCurrentGear].fChangeDownVelocity) / (m_GearRatio[nCurrentGear].fChangeUpVelocity - m_GearRatio[nCurrentGear].fChangeDownVelocity);
            }

            // the change since the last frame and the smoothing are both a frame's: worked out per 30 fps frame, else the
            // engine's inertia holds a car back less the shorter the frames are
            const float fFrames30 = MAX(0.01f, CTimer::GetTimeStepRatio30());
            const float fSmoother = CMaths::Pow(TRANSMISSION_SMOOTHER_FRAC, fFrames30);
            fVal = (fNewRevs - *pEngineRevs) / fFrames30;

            if (nFasterCheat == 1)
                fVal *= TRANSMISSION_AI_CHEAT_INERTIA_MULT;
            else if (nFasterCheat == 2)
                fVal *= TRANSMISSION_NITROS_INERTIA_MULT;

            fVal = CLAMP(1.0f - fVal * m_fEngineInertia, 0.1f, 1.0f);

            fVal = (1.0f - fSmoother) * fVal + fSmoother * *pEngineForce;

            fAcceleration *= fVal;

            *pEngineForce = fVal;
            *pEngineRevs = fNewRevs;
        }
    }

    static const float MAX_SPEED_LIMIT_RANGE = 0.05f;
    if (m_GearRatio[nCurrentGear].fMaxVelocity < 0.0f && fVelocity < fCheat * m_GearRatio[nCurrentGear].fMaxVelocity)
        fAcceleration *= 1.0f - MIN(1.0f, (fCheat * m_GearRatio[nCurrentGear].fMaxVelocity - fVelocity) / MAX_SPEED_LIMIT_RANGE);
    else if (m_GearRatio[nCurrentGear].fMaxVelocity > 0.0f && fVelocity > fCheat * m_GearRatio[nCurrentGear].fMaxVelocity)
        fAcceleration *= 1.0f - MIN(1.0f, (fVelocity - fCheat * m_GearRatio[nCurrentGear].fMaxVelocity) / MAX_SPEED_LIMIT_RANGE);

    return fAcceleration;
}
