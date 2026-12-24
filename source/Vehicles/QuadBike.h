#pragma once

#include "../Core/_types.h"
#include "Automobile.h"
#include "HandlingMgr.h"

class CPed;

class CQuadBike : public CAutomobile
{
public:
    tBikeHandlingData* pBikeHandling; // 0x988
    CRideAnimData RideAnimData;       // 0x98c
    float m_fSwingArmLength;          // 0x9a8
    float m_fForkYOffset;             // 0x9ac
    float m_fForkZOffset;             // 0x9b0
    float m_fSteerAngleTan;           // 0x9b4
    uint8 bWheelieForCamera : 1;      // 0x9b8
    CQuadBike(int, uint8);
    virtual ~CQuadBike();
    virtual void SetupSuspensionLines();
    virtual void ResetSuspension();
    virtual void ProcessControl();
    virtual bool ProcessAI(uint32& nProcContFlags);
    virtual void ProcessControlInputs(uint8 CtrlNum);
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
