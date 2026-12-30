#pragma once

#include "../Core/_types.h"
#include "Bike.h"

class CAnimBlendAssociation;
class CColModel;
class CEntity;
class CPed;

class CBmx : public CBike
{
public:
    float m_fControlJump;
    float m_fControlPedaling;
    float m_fSprintLeanAngle;
    float m_fCrankAngle;
    float m_fPedalAngleL;
    float m_fPedalAngleR;
    float m_fMidWheelDistY;
    float m_fMidWheelFracY;
    bool m_bIsFreewheeling;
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
