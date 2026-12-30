#pragma once

#include "../Core/_types.h"
#include "Automobile.h"
#include "HandlingMgr.h"

class CPed;

class CQuadBike : public CAutomobile
{
public:
    tBikeHandlingData* pBikeHandling;
    CRideAnimData RideAnimData;
    float m_fSwingArmLength;
    float m_fForkYOffset;
    float m_fForkZOffset;
    float m_fSteerAngleTan;
    uint8 bWheelieForCamera : 1;
    CQuadBike(int, uint8);
    virtual ~CQuadBike();
    virtual void SetupSuspensionLines();
    virtual void ResetSuspension();
    virtual void ProcessControl();
    virtual bool ProcessAI(uint32& nProcContFlags);
    virtual void ProcessControlInputs(CPad* pPad);
    virtual void ProcessSuspension();
    virtual void ProcessDrivingAnims(CPed* pPed, bool playRadioAnim);
    virtual CRideAnimData* GetRideAnimData()
    {
        return &RideAnimData;
    }
    virtual void PreRender();
    virtual void Fix();
    virtual void SetupDamageAfterLoad();
};
