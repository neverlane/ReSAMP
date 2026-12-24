#pragma once

#include "../Core/_types.h"
#include "Bike.h"

class CAnimBlendAssociation;
class CColModel;
class CEntity;
class CPed;

// 0x838 bytes
class CBmx : public CBike
{
public:
    float m_fControlJump;     // 0x814
    float m_fControlPedaling; // 0x818
    float m_fSprintLeanAngle; // 0x81c
    float m_fCrankAngle;      // 0x820
    float m_fPedalAngleL;     // 0x824
    float m_fPedalAngleR;     // 0x828
    float m_fMidWheelDistY;   // 0x82c
    float m_fMidWheelFracY;   // 0x830
    bool m_bIsFreewheeling;   // 0x834
    CBmx(int, uint8);
    virtual ~CBmx();
    virtual void ProcessControl();
    virtual bool ProcessAI(uint32& nProcContFlags);
    virtual void ProcessDrivingAnims(CPed* pPed, bool playRadioAnim);
    void ProcessBunnyHop();
    static void LaunchBunnyHopCB(CAnimBlendAssociation* pAnim, void* pData);
    void GetFrameOffset(float& fZOffset, float& fAngleOffset);
    virtual void PreRender();
    virtual float FindWheelWidth(bool bRear);
    virtual bool SetUpWheelColModel(CColModel* pColModel)
    {
        return false;
    }
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
    {
        return false;
    }
    virtual void BlowUpCar(CEntity* pCulprit, bool bInACutscene);
};
