#pragma once

#include "../Collision/ColPoint.h"
#include "../ModelInfo/HierarchyIds.h"
#include "../World/Scene/Effects/Skidmarks.h"
#include "DamageMgr.h"
#include "Door.h"
#include "Vehicle.h"

class CFire;
class CPtrList;

class FxSystem_c;
class CVehicleModelInfo;

static const float BILLS_EXTENSION_LIMIT = 1.0f;

#define RHINO_NUM_SUSPENSION_LINES 12            // the rhino's suspension lines: the four wheels' and its tracks' eight road wheels (four a side)
#define NUM_BOUNCING_PANELS 3                    // CAutomobile::BouncingPanels' size
#define NITRO_INFINITE_BOOSTS 101                // a car's m_nNitroBoosts at or above this is never used up: what the nitro cheat and the taxi boost give it
// ProcessControl's nCarFlags (ProcessAI's and DoSoftGroundResistance's nProcContFlags): extra grip and drive force
// (the car cheats, AI cars chasing a wanted player, the rc bandit), more of both (a chaser far behind), bogged down in
// soft ground (no bump shakes), and the taxi boost (nitro, a boost jump on the horn)
#define PROCCONT_EXTRA_GRIP 1
#define PROCCONT_MORE_GRIP 2
#define PROCCONT_SOFT_GROUND 8
#define PROCCONT_TAXI_BOOST 0x10
// UpdateWheelMatrix's nOptionFlags, the parts of a wheel's matrix it skips: the suspension's tilt, the steering, and a
// hovering wheel's turn flat and water spray (the rhino skips the first three)
#define WHEELMATRIX_NO_TILT 1
#define WHEELMATRIX_NO_STEER 2
#define WHEELMATRIX_NO_HOVER_TILT 4
#define WHEELMATRIX_NO_HOVER_SPRAY 8

rw::Object* GetCurrentAtomicObjectCB(rw::Object* pObject, void* data);

class CAutomobile : public CVehicle
{
public:
    float GetCarPitch();
    float GetMovingCollisionOffset();
    struct CAutomobileFlags
    {
        uint8 bTaxiLight : 1;
        uint8 bShouldNotChangeColour : 1;
        uint8 bWaterTight : 1;
        uint8 bDoesNotGetDamagedUpsideDown : 1;
        uint8 bCanBeVisiblyDamaged : 1;
        uint8 bTankExplodesCars : 1;
        uint8 bIsBoggedDownInSand : 1;
        uint8 bIsMonsterTruck : 1;
    };

    CDamageManager Damage;
    CDoor Door[MAX_DOORS];
    rw::Frame* m_aCarNodes[MAX_CAR_NODES];
    CBouncingPanel BouncingPanels[NUM_BOUNCING_PANELS];
    CDoor ChassisDoor;
    CColPoint m_aWheelColPoints[MAX_WHEELS];
    float m_aWheelRatios[MAX_WHEELS];
    float m_aRatioHistory[MAX_WHEELS];
    float m_aWheelCounts[MAX_WHEELS];
    float m_fEngineRevs;
    float m_fEngineForce;
    eSkidmarkType aWheelSkidmarkType[MAX_WHEELS];
    bool bWheelBloody[MAX_WHEELS];
    bool bMoreSkidMarks[MAX_WHEELS];
    float m_aWheelPitchAngles[MAX_WHEELS];
    float m_aWheelSuspensionHeights[MAX_WHEELS];
    float m_aWheelAngularVelocity[MAX_WHEELS];
    float m_aWheelLongitudinalSlip[MAX_WHEELS];
    CAutomobileFlags m_nAutomobileFlags;
    uint16 nBrakesOn;
    uint16 m_nSuspensionHydraulics;
    uint16 m_nOldSuspensionHydraulics;
    uint32 m_nBusDoorTimer;
    uint32 m_nBusDoorStart;
    float m_fMovingStepCarry;            // TakeMovingStep's
    float m_fSuspensionLength[MAX_WHEELS];
    float m_fLineLength[MAX_WHEELS];
    float m_fHeightAboveRoad;
    float m_fRearHeightAboveRoad;
    float m_fExtraTractionMult;
    float m_fTyreTemp;
    float ZRot;
    float ZRotSpeed;
    float fPrevSpeed;
    CVector m_vecOldMoveSpeed;
    CVector m_vecOldTurnSpeed;
    float DoorRotation[MAX_DOORS];
    float m_BlowUpTimer;
    CPhysical* m_aGroundPhysicalPtrs[MAX_WHEELS];
    CVector m_aGroundOffsets[MAX_WHEELS];
    CEntity* pEntityThatSetUsOnFire;
    float LeftDoorOpenForDriveBys;
    float RightDoorOpenForDriveBys;
    float GunOrientation;
    float GunElevation;
    float HeliRequestedOrientation;
    float PropRotate;
    float CumulativeDamage;
    uint8 nNoOfContactWheels;
    uint8 m_nDriveWheelsOnGround;
    uint8 m_nDriveWheelsOnGroundLastFrame;
    float m_fGasPedalAudioRevs;
    uint32 m_aWheelState[MAX_WHEELS];
    FxSystem_c* m_pFxSysNitro1;
    FxSystem_c* m_pFxSysNitro2;
    uint8 m_HarvesterTimer;
    uint8 m_statusWhenEngineBlown;

protected:
    float m_heliDustRatio;

public:
    CAutomobile(int, uint8, uint8);
    virtual ~CAutomobile();
    virtual void SetModelIndex(uint32 index);
    virtual void ProcessControl();
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);
    virtual void PreRender();
    virtual void Render();
    virtual int32 ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints);
    virtual void ProcessControlCollisionCheck(bool bDoMovement);
    virtual void ProcessControlInputs(CPad* pPad);
    virtual void GetComponentWorldPosition(int32 component, CVector& posn);
    virtual bool IsComponentPresent(int32 component) const;
    virtual int GetNumContactWheels()
    {
        return nNoOfContactWheels;
    }
    virtual float GetHeightAboveRoad() const
    {
        return m_fHeightAboveRoad;
    }
    virtual void OpenDoor(CPed* pPed, int32 index, eDoors DoorID, float timeRatio, bool bPlaySoundSample);
    virtual float GetDooorAngleOpenRatio(const eDoors DoorId) const;
    virtual float GetDooorAngleOpenRatio(uint32 iDoorIndex) const
    {
        float f = 0.0f;
        switch (iDoorIndex)
        {
            case CAR_DOOR_LF:
                f = GetDooorAngleOpenRatio(FRONT_LEFT_DOOR);
                break;
            case CAR_DOOR_RF:
                f = GetDooorAngleOpenRatio(FRONT_RIGHT_DOOR);
                break;
            case CAR_DOOR_LR:
                f = GetDooorAngleOpenRatio(REAR_LEFT_DOOR);
                break;
            case CAR_DOOR_RR:
                f = GetDooorAngleOpenRatio(REAR_RIGHT_DOOR);
                break;
            case CAR_WINDSCREEN:
                f = 0.0f;
                break;
        }
        return f;
    }
    virtual bool IsDoorReady(eDoors DoorID) const;
    virtual bool IsDoorReady(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
            case CAR_DOOR_LF:
                b = IsDoorReady(FRONT_LEFT_DOOR);
                break;
            case CAR_DOOR_RF:
                b = IsDoorReady(FRONT_RIGHT_DOOR);
                break;
            case CAR_DOOR_LR:
                b = IsDoorReady(REAR_LEFT_DOOR);
                break;
            case CAR_DOOR_RR:
                b = IsDoorReady(REAR_RIGHT_DOOR);
                break;
            case CAR_WINDSCREEN:
                b = true;
                break;
        }
        return b;
    }
    virtual bool IsDoorFullyOpen(eDoors DoorID) const;
    virtual bool IsDoorFullyOpen(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
            case CAR_DOOR_LF:
                b = IsDoorFullyOpen(FRONT_LEFT_DOOR);
                break;
            case CAR_DOOR_RF:
                b = IsDoorFullyOpen(FRONT_RIGHT_DOOR);
                break;
            case CAR_DOOR_LR:
                b = IsDoorFullyOpen(REAR_LEFT_DOOR);
                break;
            case CAR_DOOR_RR:
                b = IsDoorFullyOpen(REAR_RIGHT_DOOR);
                break;
            case CAR_WINDSCREEN:
                b = false;
                break;
        }
        return b;
    }
    virtual bool IsDoorClosed(eDoors DoorID) const;
    virtual bool IsDoorClosed(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
            case CAR_DOOR_LF:
                b = IsDoorClosed(FRONT_LEFT_DOOR);
                break;
            case CAR_DOOR_RF:
                b = IsDoorClosed(FRONT_RIGHT_DOOR);
                break;
            case CAR_DOOR_LR:
                b = IsDoorClosed(REAR_LEFT_DOOR);
                break;
            case CAR_DOOR_RR:
                b = IsDoorClosed(REAR_RIGHT_DOOR);
                break;
            case CAR_WINDSCREEN:
                b = false;
                break;
        }
        return b;
    }
    virtual bool IsDoorMissing(eDoors DoorID) const;
    virtual bool IsDoorMissing(uint32 iDoorIndex) const
    {
        bool b = false;
        switch (iDoorIndex)
        {
            case CAR_DOOR_LF:
                b = IsDoorMissing(FRONT_LEFT_DOOR);
                break;
            case CAR_DOOR_RF:
                b = IsDoorMissing(FRONT_RIGHT_DOOR);
                break;
            case CAR_DOOR_LR:
                b = IsDoorMissing(REAR_LEFT_DOOR);
                break;
            case CAR_DOOR_RR:
                b = IsDoorMissing(REAR_RIGHT_DOOR);
                break;
            case CAR_WINDSCREEN:
                b = true;
                break;
        }
        return b;
    }
    virtual bool IsOpenTopCar() const;
    virtual void RemoveRefsToVehicle(CEntity* pEntity);
    virtual void BlowUpCar(CEntity* pCulprit, bool bInACutscene);
    virtual void BlowUpCarCutSceneNoExtras(bool bDontShakeCam, bool bDontSpawnStuff, bool bNoExplosion, bool bMakeSound);
    virtual bool SetUpWheelColModel(CColModel* pColModel);
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce);
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector* pvecCarJackOffset);
    virtual void SetupSuspensionLines();
    virtual CVector AddMovingCollisionSpeed(CVector& vecOffset);
    virtual void Fix();
    virtual void SetupDamageAfterLoad();
    virtual void DoBurstAndSoftGroundRatios();
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity* pDamageEntity, CVector* pVecDamagePos, CVector* pVecDamageNormal, eWeaponType weaponType);
    virtual bool GetTowHitchPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh);
    virtual bool GetTowBarPos(CVector& vecResult, bool bGenericPosOk, CVehicle* pVeh);
    virtual bool SetTowLink(CVehicle* pTractor, bool bWarpPosition);
    virtual bool BreakTowLink();
    virtual float FindWheelWidth(bool bRear);
    virtual bool ProcessAI(uint32& nProcContFlags);
    virtual void ResetSuspension();
    virtual void ProcessFlyingCarStuff();
    virtual void DoHoverSuspensionRatios();
    virtual void ProcessSuspension();
    void PlaceOnRoadProperly();
    void ProcessCarWheelPair(int32 nWheel1, int32 nWheel2, float fSteerAngle, CVector* aWheelSpeeds, CVector* aWheelOffsets, float fAdhesiveScalar, float fDriveForce,
                             float fFrictionForce, bool bFrontWheels);
    void FixTyre(eWheels tyre);
    void FixDoor(int32 index, eDoors iDoor);
    void FixPanel(int32 index, ePanels iPanel);
    void SetDoorDamage(eDoors DoorID, bool bDontSpawnStuff);
    void SetBumperDamage(ePanels PanelID, bool bDontSpawnStuff);
    void SetPanelDamage(ePanels PanelID, bool bDontSpawnStuff);
    void FireTruckControl(CFire* pFire);
    void UpdateWheelMatrix(int32 nWheelIndex, int32 nOptionFlags);
    // from a rear wheel to the inner one of its pair (MF_DOUBLE_REAR_WHEELS), REAR_LEFT_WHEEL or REAR_RIGHT_WHEEL
    CVector GetInnerWheelOffset(int32 nWheel);
    void DoHeliDustEffect(float power, float radiusMult);
    void HydraulicControl();
    bool UpdateMovingCollision(float fScriptControl);
    int16 TakeMovingStep(float fStepPerTimeStep);
    void ProcessBuoyancy();
    void TankControl();
    void ProcessHarvester();
    void ProcessCarOnFireAndExplode(bool forceExplode);
    void dmgDrawCarCollidingParticles(const CVector& DamagePosition, float fImpulse, eWeaponType weaponType);
    static bool m_sAllTaxiLights;
    void SetupModelNodes();
    float GetRearHeightAboveRoad() const
    {
        return m_fRearHeightAboveRoad;
    }
    void SetHeliOrientation(float Orientation);
    void ClearHeliOrientation();
    void ReduceHornCounter();
    void SetTaxiLight(bool State);
    void StopNitroEffect();
    void CloseAllDoors();
    void ProcessSwingingDoor(int32 index, eDoors DoorID);
    void DoSoftGroundResistance(uint32& nProcContFlags);
    void PopBoot();
    void ProcessAutoBusDoors();
    void BoostJumpControl();
    void NitrousControl(int8 nGiveBoosts);
    void DoNitroEffect(float keyframeTime);
    void TowTruckControl();
    CPhysical* SpawnFlyingComponent(int32 index, uint32 type);
    void LoseMissingWheels(bool bSpawn);
    void SetRotorAlpha(int32 nStaticNode, int32 nMovingNode, float fSpeedRatio);
    CPhysical* RemoveBonnetInPedCollision();
    void PopDoor(int32 index, eDoors iDoor, bool bSpawnStuff);
    void PopPanel(int32 index, ePanels iPanel, bool bSpawnStuff);
    void ScanForCrimes();
    float GetCarRoll();
    bool IsInAir();
};

static const uint16 TOWTRUCK_HOIST_DOWN_LIMIT = 20000;
