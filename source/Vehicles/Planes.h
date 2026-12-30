#pragma once

#include "Automobile.h"

class CColModel;
class CEntity;
class CPed;
class CVector;
class FxSystem_c;

#define HARRIER_NUM_NOZZLES 4            // m_fxSysNozzle's
#define PLANE_FIRE_MIN_TIME 2000
#define PLANE_FIRE_MAX_TIME 4000
class CPlane : public CAutomobile
{
public:
    static constexpr float ANDROM_COL_ANGLE_MULT = 0.00015f;
    float m_fYawControl;
    float m_fPitchControl;
    float m_fRollControl;
    float m_fThrottleControl;
    uint32 m_nStallCounter;
    float m_fEngineSpeed;
    float m_fPropellerAngle;
    float m_fLGearAngle;
    uint32 m_nDamageControlWaveCounter;
    FxSystem_c** m_GunflashFxPtrs;
    uint8 m_FiringRateMultiplier;
    uint32 m_FireMissilePressedTime;
    CEntity* m_pLastMissileTarget;
    uint32 m_LastHSMissileLOSTime : 31;
    uint32 m_bLastHSMissileLOS : 1;
    FxSystem_c* m_fxSysNozzle[HARRIER_NUM_NOZZLES];
    FxSystem_c* m_fxSysFire;
    int32 m_fireTime;
    bool m_fxActive;

    static constexpr int16 HARRIER_NOZZLE_ROTATE_LIMIT = 5000;
    static constexpr int16 HARRIER_NOZZLE_SWITCH_LIMIT = 3000;
    static constexpr float PLANE_MIN_PROP_SPEED = 0.05f;
    static constexpr float PLANE_STD_PROP_SPEED = 0.18f;
    static constexpr float PLANE_MAX_PROP_SPEED = 0.34f;
    static constexpr float PLANE_ROC_PROP_SPEED = 0.01f;

    CPlane(int, uint8);
    virtual ~CPlane();
    virtual void ProcessControl();
    virtual void ProcessControlInputs(CPad* pPad);
    virtual void ProcessFlyingCarStuff();
    virtual void PreRender();
    virtual void Render();
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity* pDamageEntity, CVector* pVecDamagePos, CVector* pVecDamageNormal, eWeaponType weaponType);
    void SetGearUp();
    void SetGearDown();
    virtual bool SetUpWheelColModel(CColModel* pColModel)
    {
        return false;
    }
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
    {
        return false;
    }
    virtual void OpenDoor(CPed* pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample);
    virtual void BlowUpCar(CEntity* pCulprit, bool bInACutscene);
    virtual void Fix();
    virtual void SetupDamageAfterLoad();
};
