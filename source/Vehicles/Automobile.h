#pragma once

#include "../Collision/ColPoint.h"
#include "../ModelInfo/HierarchyIds.h"
#include "../Renderer/World/Effects/Skidmarks.h"
#include "DamageMgr.h"
#include "Door.h"
#include "Vehicle.h"

class CFire;
class CPtrList;

class FxSystem_c;
class CVehicleModelInfo;

static const float BILLS_EXTENSION_LIMIT = 1.0f;

// the rhino's suspension lines: the four wheels' and its tracks' eight road wheels (four a side)
#define RHINO_NUM_SUSPENSION_LINES 12
// CAutomobile::BouncingPanels' size
#define NUM_BOUNCING_PANELS 3
// a car's m_nNitroBoosts at or above this is never used up: what the nitro cheat and the taxi boost give it
#define NITRO_INFINITE_BOOSTS 101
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

    CDamageManager Damage;                              // 0x5a0
    CDoor Door[MAX_DOORS];                              // 0x5b8
    rw::Frame* m_aCarNodes[MAX_CAR_NODES];              // 0x648
    CBouncingPanel BouncingPanels[NUM_BOUNCING_PANELS]; // 0x6ac
    CDoor ChassisDoor;                                  // 0x70c
    CColPoint m_aWheelColPoints[MAX_WHEELS];            // 0x724
    float m_aWheelRatios[MAX_WHEELS];                   // 0x7d4
    float m_aRatioHistory[MAX_WHEELS];                  // 0x7e4
    float m_aWheelCounts[MAX_WHEELS];                   // 0x7f4
    float m_fEngineRevs;                                // 0x804
    float m_fEngineForce;                               // 0x808
    eSkidmarkType aWheelSkidmarkType[MAX_WHEELS];       // 0x80c
    bool bWheelBloody[MAX_WHEELS];                      // 0x81c
    bool bMoreSkidMarks[MAX_WHEELS];                    // 0x820
    float m_aWheelPitchAngles[MAX_WHEELS];              // 0x824
    float m_aWheelSuspensionHeights[MAX_WHEELS];        // 0x834
    float m_aWheelAngularVelocity[MAX_WHEELS];          // 0x844
    float m_aWheelLongitudinalSlip[MAX_WHEELS];         // 0x854
    CAutomobileFlags m_nAutomobileFlags;                // 0x864
    uint16 nBrakesOn;                                   // 0x866
    uint16 m_nSuspensionHydraulics;                     // 0x868
    uint16 m_nOldSuspensionHydraulics;                  // 0x86a
    uint32 m_nBusDoorTimer;                             // 0x86c
    uint32 m_nBusDoorStart;                             // 0x870
    float m_fSuspensionLength[MAX_WHEELS];              // 0x874
    float m_fLineLength[MAX_WHEELS];                    // 0x884
    float m_fHeightAboveRoad;                           // 0x894
    float m_fRearHeightAboveRoad;                       // 0x898
    float m_fExtraTractionMult;                         // 0x89c
    float m_fTyreTemp;                                  // 0x8a0
    float ZRot;                                         // 0x8a4
    float ZRotSpeed;                                    // 0x8a8
    float fPrevSpeed;                                   // 0x8ac
    CVector m_vecOldMoveSpeed;                          // 0x8b0
    CVector m_vecOldTurnSpeed;                          // 0x8bc
    float DoorRotation[MAX_DOORS];                      // 0x8c8
    float m_BlowUpTimer;                                // 0x8e0
    CPhysical* m_aGroundPhysicalPtrs[MAX_WHEELS];       // 0x8e4
    CVector m_aGroundOffsets[MAX_WHEELS];               // 0x8f4
    CEntity* pEntityThatSetUsOnFire;                    // 0x924
    float LeftDoorOpenForDriveBys;                      // 0x928
    float RightDoorOpenForDriveBys;                     // 0x92c
    float GunOrientation;                               // 0x930
    float GunElevation;                                 // 0x934
    float HeliRequestedOrientation;                     // 0x938
    float PropRotate;                                   // 0x93c
    float CumulativeDamage;                             // 0x940
    uint8 nNoOfContactWheels;                           // 0x944
    uint8 m_nDriveWheelsOnGround;                       // 0x945
    uint8 m_nDriveWheelsOnGroundLastFrame;              // 0x946
    float m_fGasPedalAudioRevs;                         // 0x948
    uint32 m_aWheelState[MAX_WHEELS];
    FxSystem_c* m_pFxSysNitro1;    // 0x95c
    FxSystem_c* m_pFxSysNitro2;    // 0x960
    uint8 m_HarvesterTimer;        // 0x964
    uint8 m_statusWhenEngineBlown; // 0x965
protected:
    float m_heliDustRatio; // 0x968
public:
    CAutomobile(int, uint8, uint8);
    // both override CVehicle's, so their slots don't move
    virtual ~CAutomobile();
    virtual void SetModelIndex(uint32 index);
    virtual void ProcessControl();
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);
    virtual void PreRender();
    virtual void Render();
    virtual int32 ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints);
    virtual void ProcessControlCollisionCheck(bool bDoMovement);
    virtual void ProcessControlInputs(uint8 CtrlNum);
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
        // the door cases assign b and break, as in IsDoorFullyOpen and IsDoorClosed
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
        // the door cases assign b and break, as in IsDoorFullyOpen and IsDoorClosed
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
    void DoHeliDustEffect(float power, float radiusMult);
    void HydraulicControl();
    bool UpdateMovingCollision(float fScriptControl);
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

// Automobile.cpp's
extern uint16 TOWTRUCK_HOIST_DOWN_LIMIT;
