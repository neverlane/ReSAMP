#pragma once

#include "../Core/_types.h"
#include "Automobile.h"

class CColModel;
class CColPoint;
class CEntity;

class CMonsterTruck : public CAutomobile
{
public:
    float m_aBigTyreCompression[MAX_WHEELS];
    float m_fWheelRadius;
    static constexpr float DUMPER_COL_ANGLEMULT = 0.0002f;
    CMonsterTruck(int, uint8);
    virtual ~CMonsterTruck();
    virtual void SetupSuspensionLines();
    virtual void ResetSuspension();
    virtual void ProcessControl();
    virtual void ProcessControlCollisionCheck(bool bDoMovement);
    virtual void ProcessSuspension();
    virtual void PreRender();
    virtual bool SetUpWheelColModel(CColModel* pColModel)
    {
        return false;
    }
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
    {
        return false;
    }
    void ExtendSuspension();

protected:
    virtual int32 ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints);
};
