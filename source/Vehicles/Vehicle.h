#pragma once

#include "../Animation/AnimManagerData.h"
#include "../Audio/Entities/AEVehicleAudioEntity.h"
#include "../Collision/ColPoint.h"
#include "../World/Entity/Physical.h"
#include "DamageMgr.h"
#include "DriverlessControl.h"
// no VehicleModelInfo.h: each unit includes it itself
#include "../Weapons/WeaponInfo.h"
#include "HandlingMgr.h"

class CColModel;
class CColPoint;
class CPed;
class CRideAnimData;
class CBaseModelInfo;
struct UpgradePosnDesc;

class CRideAnimData
{
public:
    AssocGroupId m_animGroup;
    float m_fBarSteerAngle;
    float m_fLeanAngle;
    float m_fDesiredLeanAngle;
    float m_fLeanFwd;
    float m_fAnimLeanLeft;
    float m_fAnimLeanFwd;
    CRideAnimData();
    ~CRideAnimData();
};

// who created the vehicle
enum
{
    UNUSED_VEHICLE,
    RANDOM_VEHICLE,
    MISSION_VEHICLE,
    PARKED_VEHICLE,
    PERMANENT_VEHICLE,
};

enum eBikeWheelSpecial
{
    BIKE_WHEEL_F_STD,
    BIKE_WHEEL_R_STD,
    BIKE_WHEEL_F_SLIP,
    BIKE_WHEEL_R_SLIP,
    BIKE_WHEEL_R_HBRAKE,
    BIKE_WHEEL_R_SLIPBRAKE,
};

enum eCarLockState
{
    CARLOCK_NONE,
    CARLOCK_UNLOCKED,
    CARLOCK_LOCKED,
    CARLOCK_LOCKOUT_PLAYER_ONLY,
    CARLOCK_LOCKED_PLAYER_INSIDE,
    CARLOCK_LOCKED_INITIALLY,
    CARLOCK_FORCE_SHUT_DOORS,
    CARLOCK_LOCKED_BUT_CAN_BE_DAMAGED,
};

enum eVehicleAppearance
{
    APR_UNKNOWN,
    APR_CAR,
    APR_BIKE,
    APR_HELI,
    APR_BOAT,
    APR_PLANE,
};

struct tHandlingData;

enum eFlightModel
{
    FLIGHTMODEL_DODO,
    FLIGHTMODEL_RCPLANE,
    FLIGHTMODEL_RCHELI,
    FLIGHTMODEL_PLANE,
    FLIGHTMODEL_PLANE_LOWPOWER,
    FLIGHTMODEL_PLANE_GLIDER,
    FLIGHTMODEL_HELI,
    FLIGHTMODEL_HELI2,
    FLIGHTMODEL_AUTOGYRO,
};

enum eOrdnanceType
{
    ORDNANCE_TYPE_NONE,
    ORDNANCE_TYPE_PRIMARY,
    ORDNANCE_TYPE_SECONDARY,
};

// CVehicle::m_SelectedWeapon
enum
{
    SELECTEDWEAPON_NONE,
    SELECTEDWEAPON_GUNS,
    SELECTEDWEAPON_BOMBS,
    SELECTEDWEAPON_HSMISSILES,
    SELECTEDWEAPON_MISSILES,
};

// CVehicle::WinchType
enum
{
    WINCHTYPE_NONE,
    WINCHTYPE_MAGNET,
    WINCHTYPE_PEOPLEPICKUP,
    WINCHTYPE_RCHELI,
};

// SetComponentRotation's axis
enum
{
    ROT_AXIS_X,
    ROT_AXIS_Y,
    ROT_AXIS_Z,
};

// OverrideLights
enum
{
    NO_CAR_LIGHT_OVERRIDE,
    FORCE_CAR_LIGHTS_OFF,
    FORCE_CAR_LIGHTS_ON,
};

// the seats besides the driver's (pPassengers), the upgrade slots (m_upgrades) and the special collision models the vehicles with moving collision share (m_aSpecialColModel and its two sibling arrays)
#define MAX_PASSENGERS 8
#define NUM_VEHICLE_UPGRADES 15
#define NUM_SPECIAL_COL_MODELS 4

// m_nHealth's levels: a new vehicle's, the least ExtinguishCarFire leaves, the level the engine smokes below, and the one it burns below
#define VEHICLE_HEALTH_FULL 1000.0f
#define VEHICLE_HEALTH_EXTINGUISHED 300.0f
#define VEHICLE_HEALTH_SMOKING 650.0f
#define VEHICLE_HEALTH_ON_FIRE 250.0f

// CVehicle::BombOnBoard: no bomb, a timed or an ignition bomb fitted (the bomb button arms them), a remote one, and the timed and ignition bombs once armed
#define CARBOMB_NONE 0
#define CARBOMB_TIMED 1
#define CARBOMB_ONIGNITION 2
#define CARBOMB_REMOTE 3
#define CARBOMB_TIMED_ACTIVE 4
#define CARBOMB_ONIGNITION_ACTIVE 5
// DelayedExplosion's fuse (ms) for an armed timed bomb, and for an ignition bomb once someone drives
#define CARBOMB_TIMED_FUSE 7000
#define CARBOMB_ONIGNITION_FUSE 1000

// DoVehicleLights' nLightFlags: both sides' lights, lights whatever their damage, and no front or no rear lights
#define VEHICLE_LIGHTS_TWIN 1
#define VEHICLE_LIGHTS_IGNORE_DAMAGE 4
#define VEHICLE_LIGHTS_DISABLE_FRONT 16
#define VEHICLE_LIGHTS_DISABLE_REAR 32

// CarAlarmState: an alarm that is fitted but not sounding (any other non-zero value is the time it still sounds, in ms), and how long one sounds once set off
#define CAR_ALARM_FITTED 0xffff
#define CAR_ALARM_DURATION 15000

// FlyingControl's yaw, pitch, roll and throttle when the pad's are to be read instead
#define FLYING_CONTROL_FROM_PAD (-9999.99f)

typedef struct
{
    float fStdUpper;
    float fStdLower;
    float fJackedUpper;
    float fJackedLower;
    float fStoppedUpper;
    float fStoppedLower;
    float aScriptControl[4];
} tHydraulicData;

class CVehicle : public CPhysical
{
public:
    static float ms_fRailTrackResistanceDefault;
    CVehicle* GetVehicleTowedByThisOne()
    {
        return m_pVehicleBeingTowed;
    }
    static bool ms_forceVehicleLightsOff;
    static float ms_fRailTrackResistance;
    static float m_fAirResistanceMult;
    static bool m_bEnableMouseSteering;
    static float WHEELSPIN_TARGET_RATE;
    static float WHEELSPIN_INAIR_TARGET_RATE;
    static float WHEELSPIN_RISE_RATE;
    static float WHEELSPIN_FALL_RATE;
    static bool m_bEnableMouseFlying;
    static int m_nLastControlInput;
    static CColModel m_aSpecialColModel[NUM_SPECIAL_COL_MODELS];
    static tHydraulicData m_aSpecialHydraulicData[NUM_SPECIAL_COL_MODELS];
    static CVehicle* m_aSpecialColVehicle[NUM_SPECIAL_COL_MODELS];
    static void Shutdown();
    CAEVehicleAudioEntity m_VehicleAudioEntity; // 0x138
    tHandlingData* pHandling;                   // 0x384
    tFlyingHandlingData* pFlyingHandling;       // 0x388
    uint32 hFlagsLocal;                         // 0x38c
    CDriverlessControl DriverlessControl;       // 0x390
    struct CVehicleFlags
    {
        uint8 bIsLawEnforcer : 1;
        uint8 bIsAmbulanceOnDuty : 1;
        uint8 bIsFireTruckOnDuty : 1;
        uint8 bIsLocked : 1;
        uint8 bEngineOn : 1;
        uint8 bIsHandbrakeOn : 1;
        uint8 bLightsOn : 1;
        uint8 bFreebies : 1;
        uint8 bIsVan : 1;
        uint8 bIsBus : 1;
        uint8 bIsBig : 1;
        uint8 bLowVehicle : 1;
        uint8 bComedyControls : 1;
        uint8 bCraneMessageDone : 1;
        uint8 bTakeLessDamage : 1;
        uint8 bIsDamaged : 1;
        uint8 bHasBeenOwnedByPlayer : 1;
        uint8 bFadeOut : 1;
        uint8 bIsBeingCarJacked : 1;
        uint8 bCreateRoadBlockPeds : 1;
        uint8 bCanBeDamaged : 1;
        uint8 bOccupantsHaveBeenGenerated : 1;
        uint8 bGunSwitchedOff : 1;
        uint8 bVehicleColProcessed : 1;
        uint8 bIsCarParkVehicle : 1;
        uint8 bHasAlreadyBeenRecorded : 1;
        uint8 bPartOfConvoy : 1;
        uint8 bHeliMinimumTilt : 1;
        uint8 bAudioChangingGear : 1;
        uint8 bIsDrowning : 1;
        uint8 bTyresDontBurst : 1;
        uint8 bCreatedAsPoliceVehicle : 1;
        uint8 bRestingOnPhysical : 1;
        uint8 bParking : 1;
        uint8 bCanPark : 1;
        uint8 bFireGun : 1;
        uint8 bDriverLastFrame : 1;
        uint8 bNeverUseSmallerRemovalRange : 1;
        uint8 bIsRCVehicle : 1;
        uint8 bAlwaysSkidMarks : 1;
        uint8 bEngineBroken : 1;
        uint8 bVehicleCanBeTargetted : 1;
        uint8 bPartOfAttackWave : 1;
        uint8 bWinchCanPickMeUp : 1;
        uint8 bImpounded : 1;
        uint8 bVehicleCanBeTargettedByHS : 1;
        uint8 bSirenOrAlarm : 1;
        uint8 bHasGangLeaningOn : 1;
        uint8 bGangMembersForRoadBlock : 1;
        uint8 bDoesProvideCover : 1;
        uint8 bMadDriver : 1;
        uint8 bUpgradedStereo : 1;
        uint8 bConsideredByPlayer : 1;
        uint8 bPetrolTankIsWeakPoint : 1;
        uint8 bDisableParticles : 1;
        uint8 bHasBeenResprayed : 1;
        uint8 bUseCarCheats : 1;
        uint8 bDontSetColourWhenRemapping : 1;
        uint8 bUnknown59 : 1; // CReplay::RestoreStuffFromMem deletes a vehicle that has it
    };
    CVehicleFlags m_nVehicleFlags;          // 0x428: 60 bits, bEngineBroken being bit 1 of 0x42d (CRemote)
    uint8 m_colour1;                        // 0x430
    uint8 m_colour2;                        // 0x431
    uint8 m_colour3;                        // 0x432
    uint8 m_colour4;                        // 0x433
    int8 m_comp1;                           // 0x434
    int8 m_comp2;                           // 0x435
    int16 m_upgrades[NUM_VEHICLE_UPGRADES]; // 0x436
    float m_wheelScale;                     // 0x454
    uint16 CarAlarmState;                   // 0x458
    uint16 ForcedRandomSeed;                // 0x45a
    CPed* pDriver;                          // 0x45c
    CPed* pPassengers[MAX_PASSENGERS];      // 0x460
    uint8 m_nNumPassengers;                 // 0x480
    uint8 m_nGettingInFlags;                // 0x481
    uint8 m_nGettingOutFlags;               // 0x482
    uint8 m_nMaxPassengers;                 // 0x483
    int8 m_nNitroBoosts;                    // 0x484
    int8 m_nSpecialColModel;                // 0x485
    class CFire* m_pFire;                   // 0x488
    float m_fSteerAngle;                    // 0x48c
    float m_f2ndSteerAngle;                 // 0x490
    float m_fGasPedal;                      // 0x494
    float m_fBrakePedal;                    // 0x498
protected:
    uint8 VehicleCreatedBy; // 0x49c
public:
    uint8 BombOnBoard : 3; // 0x4a0
    uint8 OverrideLights : 2;
    uint8 WinchType : 2;
    uint8 m_GunsCycleIndex : 2; // 0x4a1
    uint8 m_OrdnanceCycleIndex : 2;
    uint8 AmmoInClip;                     // 0x4a2
    uint8 PacMansCollected;               // 0x4a3
    uint8 PedsPositionForRoadBlock;       // 0x4a4
    uint8 NumPedsForRoadBlock;            // 0x4a5
    float nBodyDirtLevel;                 // 0x4a8
    uint8 m_nCurrentGear;                 // 0x4ac
    float m_fGearChangeCount;             // 0x4b0
    float m_fWheelSpinForAudio;           // 0x4b4
    float m_nHealth;                      // 0x4b8
    CVehicle* m_pTowingVehicle;           // 0x4bc
    CVehicle* m_pVehicleBeingTowed;       // 0x4c0
    CEntity* pBombOwner;                  // 0x4c4
    uint32 TimeOfLastShotFired;           // 0x4cc
    uint16 GetOutOfCarTimer;              // 0x4d4
    uint16 DelayedExplosion;              // 0x4d6
    CEntity* pDelayedExplosionInflictor;  // 0x4d8
    float LastFrontHeight;                // 0x4dc
    float LastRearHeight;                 // 0x4e0
    uint8 NumOilSpillsToDo;               // 0x4e4
    float OilSpillLastX;                  // 0x4e8
    float OilSpillLastY;                  // 0x4ec
    eCarLockState m_eDoorLockState;       // 0x4f0
    uint32 m_LastTimePrimaryFired;        // 0x4f4
    uint32 m_LastTimeSecondaryFired;      // 0x4f8
    int8 LastDamagedWeaponType;           // 0x500
    CEntity* pLastDamageEntity;           // 0x504
    uint8 m_nRainHitCount;                // 0x508
    uint8 m_SelectedWeapon;               // 0x509
    uint32 m_cHorn;                       // 0x50c
    uint8 ComedyControlsState;            // 0x512
    CStoredCollPoly StoredCollPolys[2];   // 0x514
    uint8 m_storedCollisionLighting[4];   // 0x56c
    class FxSystem_c* m_fxSysEngOverheat; // 0x570
    class FxSystem_c* m_fxSysEngFire;     // 0x574
    class FxSystem_c* m_fxSysHeliDust;    // 0x578
    uint8 m_bLightOnFR : 1;               // 0x57c
    uint8 m_bLightOnFL : 1;
    uint8 m_bLightOnRR : 1;
    uint8 m_bLightOnRL : 1;
    uint8 m_nPlateDesign; // 0x57d, its own plate's design

protected:
    friend class CNetVehiclePool;     // sa-mp SetVehicleNumberPlate swaps the plate texture
    rw::Texture* pCustomPlateTexture; // 0x580
    float fSteer;                     // 0x584
public:
    int32 m_baseVehicleType;  // 0x588
    int32 m_vehicleType;      // 0x58c
    int16 m_remapTxdIndex;    // 0x590
    int16 m_newRemapTxdIndex; // 0x592
protected:
    rw::Texture* m_pRemapTexture; // 0x594

public:
    // the paint job it's drawn with, NULL for none
    rw::Texture* GetRemapTexture() const
    {
        return m_pRemapTexture;
    }

    CVehicle(uint8 CreatedBy);
    virtual ~CVehicle();
    virtual void SetModelIndex(uint32 index);
    virtual void DeleteRwObject();
    virtual void SpecialEntityPreCollisionStuff(CPhysical* pPhysical, bool bDoingShift, bool& bSkipTestEntirely, bool& bSkipCol, bool& bForceBuildingCol, bool& bForceSoftCol);
    virtual uint8 SpecialEntityCalcCollisionSteps(bool& bDoPreCheckAtFullSpeed, bool& bDoPreCheckAtHalfSpeed);
    virtual void PreRender();
    virtual void Render();
    virtual bool SetupLighting();
    virtual void RemoveLighting(bool reset);
    virtual void ProcessControlCollisionCheck(bool bDoMovement) {}
    virtual void ProcessControlInputs(uint8 CtrlNum) {}
    virtual void GetComponentWorldPosition(int32 component, CVector& posn) {}
    virtual bool IsComponentPresent(int32 component) const
    {
        return false;
    }
    virtual void OpenDoor(CPed* pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample) {}
    virtual void ProcessOpenDoor(CPed* pPed, uint32 nDoor, uint32 nAnimGroupId, uint32 nAnimId, float fCurrTime);
    virtual float GetDooorAngleOpenRatio(const eDoors doorId) const;
    virtual bool IsDoorReady(eDoors DoorID) const
    {
        return false;
    }
    virtual bool IsDoorFullyOpen(eDoors DoorID) const
    {
        return false;
    }
    virtual bool IsDoorClosed(eDoors DoorID) const
    {
        return false;
    }
    virtual bool IsDoorMissing(eDoors DoorID) const
    {
        return false;
    }
    virtual float GetDooorAngleOpenRatio(uint32 iDoorID) const
    {
        return 0.0f;
    }
    virtual bool IsDoorReady(uint32 iDoorID) const
    {
        return false;
    }
    virtual bool IsDoorFullyOpen(uint32 iDoorID) const
    {
        return false;
    }
    virtual bool IsDoorClosed(uint32 DoorID) const
    {
        return false;
    }
    virtual bool IsDoorMissing(uint32 iDoorID) const
    {
        return false;
    }
    virtual bool IsOpenTopCar() const
    {
        return false;
    }
    virtual void RemoveRefsToVehicle(CEntity* pEntity) {}
    virtual void BlowUpCar(CEntity* pCulprit, bool bInACutscene) {}
    virtual void BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion, bool bMakeSound) {}
    virtual bool SetUpWheelColModel(CColModel* pColModel)
    {
        return false;
    }
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce)
    {
        return false;
    }
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector* pvecCarJackOffset)
    {
        return false;
    }
    virtual void ProcessDrivingAnims(CPed* pPed, bool playRadioAnim);
    virtual CRideAnimData* GetRideAnimData()
    {
        return NULL;
    }
    virtual void SetupSuspensionLines() {}
    virtual CVector AddMovingCollisionSpeed(CVector& vecOffset)
    {
        return CVector(0.0f, 0.0f, 0.0f);
    }
    virtual void Fix() {}
    virtual void SetupDamageAfterLoad() {}
    virtual void DoBurstAndSoftGroundRatios() {}
    virtual float GetHeightAboveRoad() const
    {
        return -1.0f * CModelInfo::GetColModel(m_nModelIndex).GetBoundBoxMin().z;
    }
    virtual int GetNumContactWheels()
    {
        return 4;
    }
    virtual void VehicleDamage(float fWeaponHitImpulse, uint16 nWeaponHitPieceType, CEntity* pDamageEntity, CVector* pVecDamagePos, CVector* pVecDamageNormal,
                               eWeaponType weaponType)
    {}
    virtual bool CanPedStepOutCar(bool bIgnoreSpeedCheck) const;
    virtual bool CanPedJumpOutCar(CPed* pPed) const;
    virtual void FlagToDestroyWhenNextProcessed() {}
    virtual bool GetTowHitchPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh);
    virtual bool GetTowBarPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh);
    virtual bool SetTowLink(CVehicle* pTractor, bool bWarpPosition)
    {
        return false;
    }
    virtual bool BreakTowLink()
    {
        return false;
    }
    virtual float FindWheelWidth(bool bRear);
    void SetupRender();
    void ResetAfterRender();
    bool CanBeDeleted() const;
    void SetRemapTexDictionary(int32 index);
    int32 GetRemapIndex();
    void SetRemap(int32 index);
    void CustomCarPlate_TextureDestroy();
    void DoDriveByShootings();
    void UpdateClumpAlpha();
    void KillPedsInVehicle();
    void KillPedsGettingInVehicle();
    void UpdateWinch();
    void InitWinch(int32 ArgWinchType)
    {
        WinchType = ArgWinchType;
    }
    void ReleasePickedUpEntityWithWinch();
    CPhysical* QueryPickedUpEntityWithWinch();
    void ProcessWeapons();
    void FlyingControl(eFlightModel nType, float fYawControl, float fPitchControl, float fRollControl, float fThrottleControl);
    float HeightAboveCeiling(float Height, eFlightModel nType);
    bool DoBladeCollision(CVector vecPos, CMatrix& mat, int16 nAxisDirn, float fRadius, float fImpactMult);
    void ProcessWheel(CVector& vecForward, CVector& vecRight, CVector& vecSpeed, CVector& vecOffset, int32 nNoOfContactWheels, float fDriveAcceleration, float fDriveDeceleration,
                      float fAdhesiveLimit, char WheelNum, float* pWheelPitchIncrement, tWheelState* pWheelState, uint16 nWheelDamage);
    void ProcessBikeWheel(CVector& vecForward, CVector& vecRight, CVector& vecSpeed, CVector& vecOffset, int32 nNoOfContactWheels, float fDriveAcceleration,
                          float fDriveDeceleration, float fAdhesiveLimit, float fSideAdhesiveMult, char WheelNum, float* pWheelPitchIncrement, tWheelState* pWheelState,
                          eBikeWheelSpecial WheelSp, uint16 nWheelDamage);
    void ProcessDelayedExplosion();
    void UpdateTractorLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed);
    void SetComponentRotation(rw::Frame* pFrame, int32 nAxis, float fAngle, bool bSetRotate);
    void SetTransmissionRotation(rw::Frame* pFrame, float fHeightLeft, float fHeightRight, CVector vecWheelPos, bool bFrontAxle);
    void SetGettingInFlags(uint8 nGettingIn);
    void SetGettingOutFlags(uint8 nGettingOut);
    void ClearGettingInFlags(uint8 nGettingIn);
    void ClearGettingOutFlags(uint8 nGettingOut);
    void SetIsHandbrakeOn(bool bNewIsHandbrakeOn)
    {
        m_nVehicleFlags.bIsHandbrakeOn = bNewIsHandbrakeOn;
    }
    bool GetIsHandbrakeOn() const
    {
        return m_nVehicleFlags.bIsHandbrakeOn;
    }
    uint8 GetCurrentGear() const
    {
        return m_nCurrentGear;
    }
    void SetSteerAngle(float fAngle)
    {
        m_fSteerAngle = fAngle;
    }
    float GetSteerAngle() const
    {
        return m_fSteerAngle;
    }
    void Set2ndSteerAngle(float fAngle)
    {
        m_f2ndSteerAngle = fAngle;
    }
    float Get2ndSteerAngle() const
    {
        return m_f2ndSteerAngle;
    }
    void SetGasPedal(float fPedal)
    {
        m_fGasPedal = fPedal;
    }
    float GetGasPedal() const
    {
        return m_fGasPedal;
    }
    void SetBrakePedal(float fPedal)
    {
        m_fBrakePedal = fPedal;
    }
    float GetBrakePedal() const
    {
        return m_fBrakePedal;
    }
    bool AddPassenger(CPed* pPed);
    bool AddPassenger(CPed* pPed, uint8 nSeat);
    void RemovePassenger(CPed* pPed);
    void SetDriver(CPed* pPed);
    void RemoveDriver(bool bDontTurnOffEngine);
    void DoBoatSplashes(float fForceMag);
    void PreRenderDriverAndPassengers();
    CEntity* GetPlaneWeaponFiringStatus(bool& bFireGun, eOrdnanceType& iFireOrdnance);
    void SelectPlaneWeapon(bool bFireGun, eOrdnanceType iFireOrdnance);
    void DoPlaneGunFireFX(class CWeapon* weapon, CVector& gunOffset, CVector& wsFirePos, int fxIndex);
    void FirePlaneGuns();
    void FireUnguidedMissile(eOrdnanceType iType, bool bUseFiringRate);
    CEntity* ScanAndMarkTargetForHeatSeekingMissile(CEntity* pPreferredExistingTarget);
    void FireHeatSeakingMissile(CEntity* pTarget, eOrdnanceType iType, bool bUseFiringRate);
    void PossiblyDropFreeFallBombForPlayer(eOrdnanceType iType, bool bUseFiringRate);
    uint32 GetPlaneGunsRateOfFire();
    CVector GetPlaneGunsPosition(int num);
    uint32 GetPlaneOrdnanceRateOfFire(eOrdnanceType iType);
    CVector GetPlaneOrdnancePosition(eOrdnanceType iType);
    bool CustomCarPlate_TextureCreate(class CVehicleModelInfo* pModelInfo);
    void CustomCarPlate_BeforeRenderingStart(class CVehicleModelInfo* pModelInfo);
    void CustomCarPlate_AfterRenderingStop(class CVehicleModelInfo* pModelInfo);
    bool IsPassenger(const CPed* pPed) const;
    bool CanPedLeanOut(CPed* pPed) const;
    bool IsPassenger(int iModelIndex) const;
    bool IsDriver(const CPed* pPed) const;
    bool IsDriver(int iModelIndex) const;
    float GetPlaneGunsAutoAimAngle();
    float GetFiringRateMultiplier();
    void UpdatePassengerList();
    void ReactToVehicleDamage(CPed* pInflictor);
    float ProcessWheelRotation(tWheelState WheelState, const CVector& vecForward, const CVector& WheelSpeed, float fRadius);
    void AddDamagedVehicleParticles();
    void AddWaterSplashParticles();
    // ray traced lights: its burning engine's light, while m_fxSysEngFire burns
    void AddRtEngineFireLight();
    void AddExhaustParticles();
    uint32 AddSingleWheelParticles(tWheelState nWheelState, uint32 nWheelStatus, float fSusRatio, float fSpeed, CColPoint* pColPoint, CVector* pVecPos, float fOutsideVec,
                                   int32 nWheelIndex, uint32 nSkidmarkType, bool* pBloody, uint32 nOptionFlags);
    void DoVehicleLights(CMatrix& matVehicle, uint32 nLightFlags);
    void SetCollisionLighting(uint8 light);
    void CalculateLightingFromCollision();
    uint32 FindTyreNearestPoint(float PointX, float PointY);
    int32 GetVehicleType() const
    {
        return m_vehicleType;
    }
    int32 AddVehicleUpgrade(int32 modelId);
    void RemoveVehicleUpgrade(int32 modelId);
    bool SetVehicleUpgradeFlags(int32 modelId, int32 upgrade, int32& replacing);
    bool ClearVehicleUpgradeFlags(int32 modelId, int32 upgrade);
    rw::Atomic* CreateUpgradeAtomic(CBaseModelInfo* pUpgradeModel, const UpgradePosnDesc* pUpgradeDesc, rw::Frame* pParentFrame, bool bDamaged);
    void AddUpgrade(int32 modelId, int32 upgrade);
    void RemoveUpgrade(int32 upgrade);
    int32 GetUpgrade(int32 upgrade);
    rw::Atomic* CreateReplacementAtomic(CBaseModelInfo* pUpgradeModel, rw::Frame* pParentFrame, int32 flags, bool bDamaged, bool bCreateFrame);
    void AddReplacementUpgrade(int32 modelId, int32 component);
    void RemoveReplacementUpgrade(int32 component);
    int32 GetReplacementUpgrade(int32 component);
    void RemoveAllUpgrades();
    void SetWindowOpenFlag(uint8 nDoor);
    void ClearWindowOpenFlag(uint8 nDoor);
    void SetupUpgradesAfterLoad();

    // mod loader: CModStreaming's refresh takes the clump down before the model's files load again, and makes it again
    // after; the remap, the upgrades and the number plate stay
    struct CModRefresh
    {
        int16 remapTxdIndex;
        int16 upgrades[NUM_VEHICLE_UPGRADES];
        rw::Texture* pPlateTexture;
    };
    void DeleteRwObjectForRefresh(CModRefresh& saved);
    void CreateRwObjectAfterRefresh(const CModRefresh& saved);

    int32 GetBaseVehicleType() const
    {
        return m_baseVehicleType;
    }
    void RenderDriverAndPassengers();
    bool GetSpecialColModel();
    bool CanVehicleBeDamaged(CEntity* pInflictor, eWeaponType WeaponUsed, bool* pBeingShotAt);
    void SetComponentVisibility(rw::Frame* pFrame, uint32 flag);
    void SetEngineOn(bool bValue)
    {
        if (!m_nVehicleFlags.bEngineBroken)
            m_nVehicleFlags.bEngineOn = bValue;
        else
            m_nVehicleFlags.bEngineOn = false;
    }
    int32 GetVehicleCreatedBy() const
    {
        return VehicleCreatedBy;
    }
    void SetVehicleCreatedBy(int32 NewVehicleCreatedBy)
    {
        VehicleCreatedBy = NewVehicleCreatedBy;
    }
    bool GetIsLawEnforcer() const
    {
        return m_nVehicleFlags.bIsLawEnforcer;
    }
    eVehicleAppearance GetVehicleAppearance() const;
    void InflictDamage(CEntity* pInflictor, eWeaponType WeaponUsed, float damage, CVector Pos);
    static void* operator new(size_t nSize, int32 index);
    static void operator delete(void* pVoid, int32 index);
    bool IsUpsideDown() const;
    bool IsOnItsSide() const;
    bool CanBeDriven() const;
    bool UsesSiren() const;
    bool CarHasRoof() const;
    static void* operator new(size_t nSize);
    static void operator delete(void* pVoid);
    bool UsesTandemSeating() const
    {
        return pHandling->bTandemSeating ? true : false;
    }
    uint8 GetBodyDirtLevelUInt8()
    {
        return (uint32)nBodyDirtLevel & 0xF;
    }
    void SetBodyDirtLevel(float dirtLevel)
    {
        nBodyDirtLevel = dirtLevel;
    }
    void SetCarDoorLocks(eCarLockState NewLockState)
    {
        m_eDoorLockState = NewLockState;
    }
    bool CanPedOpenLocks(const CPed* pEnteringPed) const;
    bool CanDoorsBeDamaged() const;
    void ProcessBoatControl(struct tBoatHandlingData* pBoatHandling, float& fPrevVolume, bool bBoatHasHitWall, bool bBoatGrounded);
    void ProcessSirenAndHorn(bool bHornAvailable);
    void UpdateTrailerLink(bool bApplyFullVelocityAtHookUp, bool bApplyDistToSpeed);
    bool IsSphereTouchingVehicle(float CenterX, float CenterY, float CenterZ, float Radius);
    void MakeDirty(CColPoint& WheelColPoint);
    bool GetVehicleLightsStatus();
    void DoHeadLightReflectionSingle(CMatrix& matVehicle, bool isRight);
    void DoHeadLightReflectionTwin(CMatrix& matVehicle);
    void DoHeadLightReflection(CMatrix& matVehicle, uint32 nLightFlags, bool doLeft, bool doRight);
    bool IsAlarmActivated() const
    {
        return CarAlarmState != 0 && CarAlarmState != CAR_ALARM_FITTED && GetStatus() != STATUS_WRECKED;
    }
    void DoHeadLightBeam(int32 lightId, CMatrix& matVehicle, bool isRight);
    void ProcessCarAlarm();
    void DoFixedMachineGuns();
    void FireFixedMachineGuns();
    int GetPlaneNumGuns();
    static void SetComponentAtomicAlpha(rw::Atomic* pAtomic, int32 nAlpha);
    void ChangeLawEnforcerState(bool NewState);
    bool IsLawEnforcementVehicle() const;
    void SetCanBeDamaged(bool DamageFlag)
    {
        m_nVehicleFlags.bCanBeDamaged = DamageFlag;
    }
    void ExtinguishCarFire();
    static bool s_bPlaneGunsEjectShellCasings;
    bool DoTailLightEffect(int32 lightId, CMatrix& matVehicle, bool isRight, bool forcedOff, uint32 nLightFlags, bool lightsOn);
    bool DoHeadLightEffect(int32 lightId, CMatrix& matVehicle, bool isRight, bool forcedOff);
    void ApplyBoatWaterResistance(struct tBoatHandlingData* pBoatHandling, float fVolumeUnderWater);
    bool AddWheelDirtAndWater(CColPoint& WheelColPoint, bool bProduceWheelDrops, bool bWheelsSpinning, bool bWheelInWater);
    bool BladeColSectorList(class CPtrList& list, CColModel& TestColModel, CMatrix& mat, int16 nAxis, float fImpactMult);
    // resting on something that moves it, and waking what sleeps on an object the server moves or deletes
    bool IsOnMovingPhysical();
    static void WakeOnObject(CEntity* pObject);

    // sa-mp's CVehicle wrappers (VehicleScript.cpp)
    static CVehicle* GetNewVehicleDependingOnCarModel(int32 CarModel, uint8 CreatedBy);
    static CVehicle* CreateCarForScript(int32 ModelIndex, CVector vecPosition, bool bAddToMissionCleanup);
    void SetCoordsOfScriptCar(float NewX, float NewY, float NewZ, bool bClearCarOrientation, bool bAddOffset);
    static CVehicle* CreateScriptVehicle(int iModel, const CVector& vecPos, float fRotation);
    static CVehicle* CreateScriptTrain(int iModel, const CVector& vecPos, float fRotation, CVehicle* pLastTrain);
    static void DestroyScriptVehicle(CVehicle* pVehicle);
    // sa-mp's damage status bits (panels, doors, lights, tyres)
    void ApplyDamageStatus(uint32 dwPanels, uint32 dwDoors, uint8 byteLights, uint8 byteTires);
    void ApplyTireStatus(uint8 byteTires);
    void SetDoorsLocked(bool bLocked);
    void SetNumberPlateText(const char* szPlate);
    // SetVehicleParamsEx parts
    void SetAlarmParams(uint8 alarm, uint8 siren);
    void SetDoorParams(const uint8 params[16]);
    // a driver or any passenger
    bool IsOccupied();
};

// Vehicle.cpp's
bool IsVehiclePointerValid(CVehicle* pVeh);
void DestroyVehicleAndDriverAndPassengers(CVehicle* pVehicle);
