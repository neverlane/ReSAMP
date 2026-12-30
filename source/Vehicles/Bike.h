#pragma once

#include "../Collision/ColPoint.h"
#include "../Core/Maths/Matrix.h"
#include "../World/Scene/Effects/Skidmarks.h"
#include "HandlingMgr.h"
#include "Vehicle.h"

class CColModel;
class CEntity;
class CPed;
class CPhysical;

#define NUM_BIKE_WHEELS 2            // the front's 0, the rear's 1
#define NUM_BIKE_WHEEL_LINES 4
// the start z lines 0 and 1 are marked with, so SetupSuspensionLines can tell a first set-up and a
// reset
#define BIKE_LINE_NOT_SET_UP 99999.99f
#define BIKE_BURN_TIME_TO_BLOW_UP 5000.0f            // ms
#define BIKE_NO_KNOCKOFF_DIRECTION (-10)             // DamageKnockOffRider's direction for the knock-off events before it has the driver's

class CBike : public CVehicle
{
public:
    struct CBikeFlags
    {
        uint8 bShouldNotChangeColour : 1;
        uint8 bPanelsAreThougher : 1;
        uint8 bWaterTight : 1;
        uint8 bGettingPickedUp : 1;
        uint8 bOnSideStand : 1;
        uint8 bPlayerBoost : 1;
        uint8 bEngineOnFire : 1;
        uint8 bWheelieForCamera : 1;
    };
    rw::Frame* m_aBikeNodes[10];
    bool m_bLeanMatrix;
    CMatrix m_LeanMatrix;
    CBikeFlags m_nBikeFlags;
    CVector m_vecAveGroundNormal;
    CVector m_vecGroundRight;
    CVector m_vecOldSpeedForPlayback;
    tBikeHandlingData* pBikeHandling;
    CRideAnimData RideAnimData;
    uint8 m_nWheelStatus[NUM_BIKE_WHEELS];
    CColPoint m_aWheelColPoints[NUM_BIKE_WHEEL_LINES];
    float m_aWheelRatios[NUM_BIKE_WHEEL_LINES];
    float m_aRatioHistory[NUM_BIKE_WHEEL_LINES];
    float m_aWheelCounts[NUM_BIKE_WHEEL_LINES];
    eSkidmarkType aWheelSkidmarkType[NUM_BIKE_WHEELS];
    bool bWheelBloody[NUM_BIKE_WHEELS];
    bool bMoreSkidMarks[NUM_BIKE_WHEELS];
    float m_aWheelPitchAngles[NUM_BIKE_WHEELS];
    float m_aWheelAngularVelocity[NUM_BIKE_WHEELS];
    float m_aWheelSuspensionHeights[NUM_BIKE_WHEELS];
    float m_aWheelOrigHeights[NUM_BIKE_WHEELS];
    float m_fSuspensionLength[NUM_BIKE_WHEEL_LINES];
    float m_fLineLength[NUM_BIKE_WHEEL_LINES];
    float m_fHeightAboveRoad;
    float m_fExtraTractionMult;
    float m_fSwingArmLength;
    float m_fForkYOffset;
    float m_fForkZOffset;
    float m_fSteerAngleTan;
    uint16 nBrakesOn;
    float m_fTyreTemp;
    float m_fBrakingSlide;
    uint8 m_nFixLeftHand;
    uint8 m_nFixRightHand;
    uint8 m_nTestPedCollision;
    float fPrevSpeed;
    float m_BlowUpTimer;
    CPhysical* m_aGroundPhysicalPtrs[NUM_BIKE_WHEEL_LINES];
    CVector m_aGroundOffsets[NUM_BIKE_WHEEL_LINES];
    CEntity* pEntityThatSetUsOnFire;
    uint8 nNoOfContactWheels;
    uint8 m_nDriveWheelsOnGround;
    uint8 m_nDriveWheelsOnGroundLastFrame;
    float m_fGasPedalAudioRevs;
    tWheelState m_aWheelState[NUM_BIKE_WHEELS];

    CBike(int, uint8);
    virtual int GetNumContactWheels()
    {
        return nNoOfContactWheels;
    }
    virtual ~CBike();
    virtual void SetupSuspensionLines();
    virtual float GetHeightAboveRoad() const
    {
        return m_fHeightAboveRoad;
    }
    virtual void ProcessControl();
    virtual bool ProcessAI(uint32& nProcContFlags);
    virtual void ProcessControlCollisionCheck(bool bDoMovement);
    virtual void ProcessControlInputs(CPad* pPad);
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);
    virtual void PreRender();
    virtual void Render();
    virtual void GetComponentWorldPosition(int32 component, CVector& posn);
    virtual bool IsComponentPresent(int32 component) const;
    virtual void RemoveRefsToVehicle(CEntity* pEntity);
    virtual void BlowUpCar(CEntity* pCulprit, bool bInACutscene);
    virtual bool SetUpWheelColModel(CColModel* pColModel);
    virtual bool BurstTyre(uint8 nWheelPieceType, bool bApplyForce);
    virtual void DoBurstAndSoftGroundRatios();
    virtual bool IsRoomForPedToLeaveCar(uint32 nDoor, CVector* pvecCarJackOffset);
    virtual void ProcessDrivingAnims(CPed* pPed, bool playRadioAnim);
    virtual CRideAnimData* GetRideAnimData()
    {
        return &RideAnimData;
    }
    virtual void ProcessOpenDoor(CPed* pPed, uint32 nDoor, uint32 nimGroupId, uint32 nAnimId, float fCurrTime) {}
    virtual bool IsDoorReady(eDoors DoorID) const
    {
        return true;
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
        return true;
    }
    virtual bool IsDoorReady(uint32 iDoorID) const
    {
        return true;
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
        return true;
    }
    virtual void Fix();
    virtual void SetupDamageAfterLoad();
    virtual float FindWheelWidth(bool bRear);
    virtual void VehicleDamage(float fImpulse, uint16 nPieceType, CEntity* pDamageEntity, CVector* pVecDamagePos, CVector* pVecDamageNormal, eWeaponType weaponType);
    virtual int32 ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints);
    virtual void SetModelIndex(uint32 index);
    void ReduceHornCounter();
    void ProcessBuoyancy();
    void ResetSuspension();
    void DoSoftGroundResistance(uint32& nProcContFlags);
    static void ProcessRiderAnims(CPed* pPed, CVehicle* pVehicle, CRideAnimData* pRideData, tBikeHandlingData* pBikeHandData, int16 nFlags);
    void FixHandsToBars(CPed* pPed);
    void CalculateLeanMatrix();
    void PlaceOnRoadProperly();
    void GetCorrectedWorldDoorPosition(CVector& vecPosToRunTo, CVector vecAnimOffset, CVector vecSeatPos);
    static bool DamageKnockOffRider(CVehicle* pVehicle, float fImpulse, uint16 nPieceType, CEntity* pDamageEntity, CVector& vecDamagePos, CVector& vecDamageNormal);

    void SetupModelNodes();
};
