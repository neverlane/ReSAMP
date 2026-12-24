#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Core/Maths/Vector.h"
#include "../Core/Maths/Vector2D.h"
#include "../Core/_types.h"

class CAutomobile;
class CEntity;
class CObject;
class CPad;
class CPed;
class CPedClothesDesc;
class CPlayerPed;
class CPtrList;
class CTrain;
class CVehicle;
class CWanted;

class CPlayerPedData
{
public:
    CWanted* m_Wanted;
    CPedClothesDesc* m_pClothes;
    CVector2D m_vecFightMovement;
    float m_moveBlendRatio;
    float m_fSprintEnergy;
    float m_fSprintControlCounter;
    int8 m_nChosenWeapon;
    uint8 m_nCarDangerCounter;
    int32 m_nStandStillTimer;
    uint32 m_nHitAnimDelayTimer;
    float m_fAttackButtonCounter;
    uint32 m_bStoppedMoving : 1;
    uint32 m_bAdrenaline : 1;
    uint32 m_bHaveTargetSelected : 1;
    uint32 m_bFreeAiming : 1;
    uint32 bCanBeDamaged : 1;
    uint32 m_bRequireHandleBreath : 1;
    uint32 m_bInVehicleDontAllowWeaponChange : 1;
    uint32 m_bRenderWeapon : 1;
    uint32 m_AdrenalineEndTime;
    uint8 m_nDrunkenness;
    bool m_bFadeDrunkenness;
    float m_fBreath;
    AssocGroupId m_MeleeWeaponAnimReferenced;
    AssocGroupId m_MeleeWeaponAnimReferencedExtra;
    float m_fFPSMoveHeading;
    float m_fLookPitch;
    float m_fGunSpinSpeed;
    uint32 m_LastTimeFiring;
    uint32 m_nTargetBone;
    CVector m_vecTargetBoneOffset;
    bool m_bPlayerSprintDisabled;
    bool m_bDontAllowWeaponChange;
    bool m_bForceInteriorLighting;
    int8 m_wetness;
    uint8 m_waterCoverPerc;
    float m_waterHeight;
    uint32 m_FireHSMissilePressedTime;
    CEntity* m_LastHSMissileTarget;
    uint32 m_LastHSMissileLOSTime : 31;
    uint32 m_bLastHSMissileLOS : 1;
    // the drowning damage's fraction carried between frames, so it is dealt as at 30 fps
    float m_fDrownDamageCarry;
    CPlayerPedData();
    ~CPlayerPedData();
    void AllocateData();
    void SetInitialState();
    void DeAllocateData();
};

// the highest score (Score, DisplayScore)
#define PLAYER_MAX_SCORE 999999999
// MakePlayerSafe's ExtinguishRange from the phones, a restart, a cutscene and the scripts: every fire on the map
#define PLAYER_SAFE_EXTINGUISH_RANGE 10000.0f
// Process's stunt records: how long a stunt may break off and go on, and the shortest two-wheel, wheelie and
// stoppie that set a record, in milliseconds
#define PLAYER_STUNT_GRACE_TIME 500
#define PLAYER_TWO_WHEELS_MIN_RECORD_TIME 2000
#define PLAYER_WHEELIE_MIN_RECORD_TIME 5000
#define PLAYER_STOPPIE_MIN_RECORD_TIME 2000
// the upside-down checks in a row (two each when fully upside down) that set the player's car on fire
#define PLAYER_MAX_UPSIDE_DOWN_CHECKS 6

class CPlayerInfo
{
public:
    // PlayerState: playing, or why the player is being restarted
    enum
    {
        PLAYERSTATE_PLAYING,
        PLAYERSTATE_HASDIED,
    };
    CPlayerPed* pPed;
    CPlayerPedData PlayerPedData;
    int32 Score;
    int32 DisplayScore;
    uint32 vehicle_time_counter;
    bool m_bTryingToExitCar;
    CVehicle* pLastTargetVehicle;
    uint8 PlayerState;
    uint32 LastTimeEnergyLost;
    uint32 LastTimeArmourLost;
    uint32 LastTimeBigGunFired;
    uint32 TimesUpsideDownInARow;
    uint32 nCarTwoWheelCounter;
    float fCarTwoWheelDist;
    uint32 nCarLess3WheelCounter;
    uint32 nBikeRearWheelCounter;
    float fBikeRearWheelDist;
    uint32 nBikeFrontWheelCounter;
    float fBikeFrontWheelDist;
    uint32 nTempBufferCounter;
    uint32 nBestCarTwoWheelsTimeMs;
    float fBestCarTwoWheelsDistM;
    uint32 nBestBikeWheelieTimeMs;
    float fBestBikeWheelieDistM;
    uint32 nBestBikeStoppieTimeMs;
    float fBestBikeStoppieDistM;
    bool DoesNotGetTired;
    bool FastReload;
    bool FireProof;
    uint8 MaxHealth;
    uint8 MaxArmour;
    bool bCanDoDriveBy;
    bool m_bParachuteReferenced;
    uint32 m_nRequireParachuteTimer;
    CPlayerInfo();
    void Clear();
    void Process(int32 PlayerNumber);
    void FindClosestCarSectorList(CPtrList& list, CPed* pPed, float MinX, float MinY, float MaxX, float MaxY, float* pCloseness, CVehicle** ppClosestVehicle);
    void EvaluateCarPosition(CEntity* pEntity, CPed* pPed, float Distance, float* pCloseness, CVehicle** ppClosestVehicle);
    CVector GetSpeed();
    CVector GetPos();
    bool IsRestartingAfterDeath();
    void MakePlayerSafe(bool bSafeState, float ExtinguishRange);
    void SetLastTargetVehicle(CVehicle* pTargetVehicle);
    CVehicle* GetLastTargetVehicle() const
    {
        return pLastTargetVehicle;
    }
    void StreamParachuteWeapon(bool bAllowParachute);
    void GivePlayerParachute();
};

// -1 is the local player
CVector FindPlayerCoors(int32 Player = -1);
const CVector& FindPlayerSpeed(int32 Player = -1);
CVehicle* FindPlayerVehicle(int32 Player = -1);
CEntity* FindPlayerEntity(int32 Player = -1);
CTrain* FindPlayerTrain(int32 Player = -1);
CPlayerPed* FindPlayerPed(int32 Player = -1);
CWanted* FindPlayerWanted(int32 Player = -1);
const CVector& FindPlayerCentreOfWorld(int32 Player = -1);
const CVector& FindPlayerCentreOfWorld_NoSniperShift(int32 Player);
CVector FindPlayerCentreOfWorldForMap(int32 Player = -1);
float FindPlayerHeading(int32 Player = -1);
float FindPlayerHeight();
