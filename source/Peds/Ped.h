#pragma once

#include <stddef.h>

class CAnimBlendAssociation;
#include "../Animation/AnimManagerData.h"
#include "../Audio/Entities/AEPedAudioEntity.h"
#include "../Audio/Entities/AEPedSpeechAudioEntity.h"
#include "../Audio/Entities/AEPedWeaponAudioEntity.h"
#include "../Collision/ColPoint.h"
#include "../Core/Maths/Vector2D.h"
#include "../ModelInfo/PedModelInfo.h"
#include "../Weapons/Weapon.h"
#include "../World/Entity/Physical.h"
#include "IK/PedIK.h"

class CPtrList;
class CPedIntelligence;
class CPlayerPedData;
class CPedStats;
class CWanted;
class CColPoint;
class CPedDamageResponse;
struct AnimBlendFrameData;
class CVehicle;
class CControllerState;
struct ShotData;

enum ePedState
{
    PED_NONE,
    PED_IDLE,
    PED_LOOK_ENTITY,
    PED_LOOK_HEADING,
    PED_WANDER_RANGE,
    PED_WANDER_PATH,
    PED_SEEK_POSITION,
    PED_SEEK_ENTITY,
    PED_FLEE_POSITION,
    PED_FLEE_ENTITY,
    PED_PURSUE,
    PED_FOLLOW_PATH,
    PED_SNIPER_MODE,
    PED_ROCKETLAUNCHER_MODE,
    PED_DUMMY,
    PED_PAUSE,
    PED_ATTACK,
    PED_FIGHT,
    PED_FACE_PHONE,
    PED_MAKE_PHONECALL,
    PED_CHAT,
    PED_MUG,
    PED_AIMGUN,
    PED_AI_CONTROL,
    PED_SEEK_CAR,
    PED_SEEK_BOAT_POSITION,
    PED_FOLLOW_ROUTE,
    PED_CPR,
    PED_SOLICIT,
    PED_BUY_ICE_CREAM,
    PED_INVESTIGATE_EVENT,
    PED_EVADE_STEP,
    PED_ON_FIRE,
    PED_SUNBATHE,
    PED_FLASH,
    PED_JOG,
    PED_ANSWER_MOBILE,
    PED_HANG_OUT,
    PED_STATES_NO_AI,
    PED_ABSEIL_FROM_HELI,
    PED_SIT,
    PED_JUMP,
    PED_FALL,
    PED_GETUP,
    PED_STAGGER,
    PED_EVADE_DIVE,
    PED_STATES_CAN_SHOOT,
    PED_ENTER_TRAIN,
    PED_EXIT_TRAIN,
    PED_ARREST_PLAYER,
    PED_DRIVING,
    PED_PASSENGER,
    PED_TAXI_PASSENGER,
    PED_OPEN_DOOR,
    PED_DIE,
    PED_DEAD,
    PED_DIE_BY_STEALTH,
    PED_CARJACK,
    PED_DRAGGED_FROM_CAR,
    PED_ENTER_CAR,
    PED_STEAL_CAR,
    PED_EXIT_CAR,
    PED_HANDS_UP,
    PED_DEPLOY_STINGER,
    PED_NUM_STATES,
};

// a ped's weapon slots, WEAPONSLOT_TYPE_UNARMED to WEAPONSLOP_TYPE_DETONATOR (m_WeaponSlots)
#define NUM_WEAPON_SLOTS 13

enum eMoveState
{
    PEDMOVE_NONE,
    PEDMOVE_STILL,
    PEDMOVE_TURN_L,
    PEDMOVE_TURN_R,
    PEDMOVE_WALK,
    PEDMOVE_JOG,
    PEDMOVE_RUN,
    PEDMOVE_SPRINT,
};

// CharCreatedBy values
enum
{
    UNUSED_CHAR,
    RANDOM_CHAR,
    MISSION_CHAR,
};

class CPedFlags
{
public:
    unsigned int bIsStanding : 1;
    unsigned int bWasStanding : 1;
    unsigned int bIsLooking : 1;
    unsigned int bIsRestoringLook : 1;
    unsigned int bIsAimingGun : 1;
    unsigned int bIsRestoringGun : 1;
    unsigned int bCanPointGunAtTarget : 1;
    unsigned int bIsTalking : 1;
    unsigned int bInVehicle : 1;
    unsigned int bIsInTheAir : 1;
    unsigned int bIsLanding : 1;
    unsigned int bHitSomethingLastFrame : 1;
    unsigned int bIsNearCar : 1;
    unsigned int bRenderPedInCar : 1;
    unsigned int bUpdateAnimHeading : 1;
    unsigned int bRemoveHead : 1;
    unsigned int bFiringWeapon : 1;
    unsigned int bHasACamera : 1;
    unsigned int bPedIsBleeding : 1;
    unsigned int bStopAndShoot : 1;
    unsigned int bIsPedDieAnimPlaying : 1;
    unsigned int bStayInSamePlace : 1;
    unsigned int bKindaStayInSamePlace : 1;
    unsigned int bBeingChasedByPolice : 1;
    unsigned int bNotAllowedToDuck : 1;
    unsigned int bCrouchWhenShooting : 1;
    unsigned int bIsDucking : 1;
    unsigned int bGetUpAnimStarted : 1;
    unsigned int bDoBloodyFootprints : 1;
    unsigned int bDontDragMeOutCar : 1;
    unsigned int bStillOnValidPoly : 1;
    unsigned int bAllowMedicsToReviveMe : 1;
    unsigned int bResetWalkAnims : 1;
    unsigned int bOnBoat : 1;
    unsigned int bBusJacked : 1;
    unsigned int bFadeOut : 1;
    unsigned int bKnockedUpIntoAir : 1;
    unsigned int bHitSteepSlope : 1;
    unsigned int bCullExtraFarAway : 1;
    unsigned int bTryingToReachDryLand : 1;
    unsigned int bCollidedWithMyVehicle : 1;
    unsigned int bRichFromMugging : 1;
    unsigned int bChrisCriminal : 1;
    unsigned int bShakeFist : 1;
    unsigned int bNoCriticalHits : 1;
    unsigned int bHasAlreadyBeenRecorded : 1;
    unsigned int bUpdateMatricesRequired : 1;
    unsigned int bFleeWhenStanding : 1;
    unsigned int bMiamiViceCop : 1;
    unsigned int bIsDrowning : 1;
    unsigned int bDrownsInWater : 1;
    unsigned int bHeadStuckInCollision : 1;
    unsigned int bDeadPedInFrontOfCar : 1;
    unsigned int bStayInCarOnJack : 1;
    unsigned int bDontFight : 1;
    unsigned int bDoomAim : 1;
    unsigned int bCanBeShotInVehicle : 1;
    unsigned int bPushedAlongByCar : 1;
    unsigned int bNeverEverTargetThisPed : 1;
    unsigned int bThisPedIsATargetPriority : 1;
    unsigned int bCrouchWhenScared : 1;
    unsigned int bKnockedOffBike : 1;
    unsigned int bDonePositionOutOfCollision : 1;
    unsigned int bDontRender : 1;
    unsigned int bHasBeenAddedToPopulation : 1;
    unsigned int bHasJustLeftCar : 1;
    unsigned int bIsInDisguise : 1;
    unsigned int bDoesntListenToPlayerGroupCommands : 1;
    unsigned int bHasJustSoughtCover : 1;
    unsigned int bKilledByStealth : 1;
    unsigned int bDoesntDropWeaponsWhenDead : 1;
    unsigned int bCalledPreRender : 1;
    unsigned int bBloodPuddleCreated : 1;
    unsigned int bPartOfAttackWave : 1;
    unsigned int bClearRadarBlipOnDeath : 1;
    unsigned int bNeverLeavesGroup : 1;
    unsigned int bTestForBlockedPositions : 1;
    unsigned int bRightArmBlocked : 1;
    unsigned int bLeftArmBlocked : 1;
    unsigned int bDuckRightArmBlocked : 1;
    unsigned int bMidriffBlockedForJump : 1;
    unsigned int bFallenDown : 1;
    unsigned int bUseAttractorInstantly : 1;
    unsigned int bDontAcceptIKLookAts : 1;
    unsigned int bHasAScriptBrain : 1;
    unsigned int bWaitingForScriptBrainToLoad : 1;
    unsigned int bHasGroupDriveTask : 1;
    unsigned int bCanExitCar : 1;
    unsigned int CantBeKnockedOffBike : 2;
    unsigned int bHasBeenRendered : 1;
    unsigned int bIsCached : 1;
    unsigned int bPushOtherPeds : 1;
    unsigned int bHasBulletProofVest : 1;
    unsigned int bUsingMobilePhone : 1;
    unsigned int bUpperBodyDamageAnimsOnly : 1;
    unsigned int bStuckUnderCar : 1;
    unsigned int bKeepTasksAfterCleanUp : 1;
    unsigned int bIsDyingStuck : 1;
    unsigned int bIgnoreHeightCheckOnGotoPointTask : 1;
    unsigned int bForceDieInCar : 1;
    unsigned int bCheckColAboveHead : 1;
    unsigned int bIgnoreWeaponRange : 1;
    unsigned int bDruggedUp : 1;
    unsigned int bWantedByPolice : 1;
    unsigned int bSignalAfterKill : 1;
    unsigned int bCanClimbOntoBoat : 1;
    unsigned int bPedHitWallLastFrame : 1;
    unsigned int bIgnoreHeightDifferenceFollowingNodes : 1;
    unsigned int bMoveAnimSpeedHasBeenSetByTask : 1;
    unsigned int bGetOutUpsideDownCar : 1;
    unsigned int bJustGotOffTrain : 1;
    unsigned int bDeathPickupsPersist : 1;
    unsigned int bTestForShotInVehicle : 1;
    unsigned int bUnknown117 : 1; // ~CPlayerPed keeps the group when it's set
};

// CantBeKnockedOffBike values
enum
{
    KNOCKOFFBIKE_DEFAULT,
    KNOCKOFFBIKE_NEVER,
    KNOCKOFFBIKE_ALWAYSNORMAL,
    KNOCKOFFBIKE_EASY,
};

// m_fHitHeadHeight when nothing is above the ped's head
#define PED_NO_HIT_HEAD_HEIGHT 99999.99f

class CPedIntelligence;

class CPed : public CPhysical
{
    // CreateFirstSubTask stores m_nPedState without SetPedState
    friend class CTaskComplexLeaveCarAndDie;

public:
    bool IsWearingGoggles()
    {
        return m_pGogglesClump != NULL;
    }
    void SetIsStanding(bool bIsStanding)
    {
        m_nPedFlags.bIsStanding = bIsStanding;
    }
    void SetWasStanding(bool bWasStanding)
    {
        m_nPedFlags.bWasStanding = bWasStanding;
    }
    void KillPedWithCar(CVehicle* pVehicle, float fImpulse, bool bAddAnims);
    static void ShoulderBoneRotation(rw::Clump* pClump);
    CPedIntelligence* GetPedIntelligence() const
    {
        return m_pPedIntelligence;
    }
    CAEPedAudioEntity m_PedAudioEntity;
    CAEPedSpeechAudioEntity m_PedSpeechAudioEntity;
    CAEPedWeaponAudioEntity m_PedWeaponAudioEntity;
    CStoredCollPoly m_storedCollPoly;
    CPedFlags m_nPedFlags;
    CPedIntelligence* m_pPedIntelligence;

protected:
    CPlayerPedData* m_pPlayerData;
    uint8 CharCreatedBy;

public:
    AnimBlendFrameData* m_aPedFrames[19];
    AssocGroupId m_motionAnimGroup;
    CVector2D m_extractedVelocity;
    rw::Clump* m_pWeaponClump;
    rw::Frame* m_pWeaponFlashFrame;
    rw::Clump* m_pGogglesClump;
    bool* m_pbGogglesEffect;
    int16 m_nGunFlashBlendAmount;
    int16 m_nGunFlashBlendOutRate;
    int16 m_nGunFlashBlendAmount2;
    int16 m_nGunFlashBlendOutRate2;
    static uint16 m_sGunFlashBlendStart;
    CPedIK m_ik;

private:
    friend class CTaskSimpleCarSetPedOut;
    friend class CTaskSimpleCarSetPedSlowDraggedOut;
    friend class CTaskSimpleCarSlowDragPedOut;
    friend class CEventHandler; // ComputeReviveResponse stores m_nPedState
    ePedState m_nPedState;

public:
    eMoveState m_eMoveState;
    eMoveState m_eMoveStateAnim;
    float m_nHealth;
    float m_nMaxHealth;
    float m_nArmour;
    CVector2D m_vecCurrentVelocity;
    float m_fCurrentHeading;
    float m_fDesiredHeading;
    float m_fHeadingChangeRate;
    float m_fHeadingChangeRateAccel;
    CPhysical* m_pGroundPhysical;
    CVector m_vecGroundOffset;
    CVector m_vecGroundNormal;
    CEntity* m_pEntityStandingOn;
    float m_fHitHeadHeight;
    CVehicle* m_pMyVehicle;
    int32 m_nPedType;
    CPedStats* m_pPedStats;
    CWeapon m_WeaponSlots[NUM_WEAPON_SLOTS];
    eWeaponType m_eStoredWeapon;
    int32 m_nOriginalWeaponAmmo;
    eWeaponType m_eDelayedWeapon;
    uint32 m_delayedAmmo;
    int8 m_nCurrentWeapon;
    uint8 m_nShootRate;
    uint8 m_nShootingAccuracy;
    CEntity* m_pEntLockOnTarget;
    uint8 m_nWeaponSkill;
    uint8 m_nExtraMeleeCombo;
    uint8 m_nExtraMeleeComboFlags;
    uint8 BleedingFrames;
    class CFire* m_pFire;
    float FireDamageMultiplier;
    CEntity* m_pEntLookEntity;
    float m_fLookHeading;
    int32 WeaponModelInHand;
    uint32 m_nLookTimer;
    uint32 m_nAttackTimer;
    uint32 m_nTimeOfDeath;
    int8 m_nLimbRemoveIndex;
    float m_wobble;
    float m_wobbleSpeed;
    int8 LastDamagedWeaponType;
    CEntity* pLastDamageEntity;
    uint32 LastDamagedTime;
    CVector m_vecAttachOffset;
    uint16 m_nAttachLookDirn;
    float m_fAttachHeadingLimit;
    float m_fAttachVerticalLimit;
    class CEntryExit* m_pLastEntryExit;
    int16 StreamedScriptBrainToLoad;
    uint32 LastTalkSfx;

    uint8 GetCharCreatedBy() const
    {
        return CharCreatedBy;
    }
    explicit CPed(uint32);
    virtual ~CPed();
    static void* operator new(size_t nSize);
    static void* operator new(size_t nSize, int32 index);
    static void operator delete(void* pVoid);
    static void operator delete(void* pVoid, int32 index);
    virtual void SetModelIndex(uint32 index);
    virtual void DeleteRwObject();
    virtual void ProcessControl();
    virtual void Teleport(CVector NewCoors, bool bClearOrientation);
    virtual void SpecialEntityPreCollisionStuff(CPhysical* pPhysical, bool bDoingShift, bool& bSkipTestEntirely, bool& bSkipCol, bool& bForceBuildingCol, bool& bForceSoftCol);
    virtual uint8 SpecialEntityCalcCollisionSteps(bool& bDoPreCheckAtFullSpeed, bool& bDoPreCheckAtHalfSpeed);
    virtual void PreRender();
    virtual void Render();
    rw::Clump* PlaceGoggles();
    rw::Clump* PlaceWeapon(bool bLeftHand);
    virtual bool SetupLighting();
    virtual void RemoveLighting(bool reset);
    virtual void FlagToDestroyWhenNextProcessed();
    virtual int32 ProcessEntityCollision(CEntity* pEntity, CColPoint* aColPoints);
    virtual void SetMoveAnim();
    void SetRadioStation();
    void SetCharCreatedBy(const uint8 a);
    int16 Say(uint16 Phrase, uint32 StartTimeDelay, float Probability, bool bOverideSilence, bool bForceAudible, bool bFrontEnd);
    static void Initialise();
    void SetPedStats(ePedStats nIndex);
    bool IsPointerValid();
    bool OurPedCanSeeThisEntity(CEntity* pEntity, bool bForTargetingPurposes);
    int32 GetLocalDirection(const CVector2D& dir);
    bool IsPedInControl();
    bool IsPedShootable();
    bool CanStrafeOrMouseControl();
    void DoFootLanded(bool left, bool doWobble);
    void CalculateNewVelocity();
    void UpdatePosition();
    void CalculateNewOrientation();
    CWeapon* GetWeapon()
    {
        return &m_WeaponSlots[m_nCurrentWeapon];
    }
    void SetShootingAccuracy(uint8 nShotAcc)
    {
        m_nShootingAccuracy = nShotAcc;
    }
    void SetWeaponLockOnTarget(CEntity* pEntLockOnTarget)
    {
        if (m_pEntLockOnTarget)
            m_pEntLockOnTarget->CleanUpOldReference(&m_pEntLockOnTarget);
        m_pEntLockOnTarget = pEntLockOnTarget;
        if (m_pEntLockOnTarget)
            m_pEntLockOnTarget->RegisterReference(&m_pEntLockOnTarget);
    }
    CEntity* GetWeaponLockOnTarget() const
    {
        return m_pEntLockOnTarget;
    }
    bool HasWeaponLockOnTarget()
    {
        return m_pEntLockOnTarget != NULL;
    }
    void AddWeaponModel(int32 weaponId);
    void RemoveWeaponModel(int32 weaponId);
    void AddGogglesModel(int32 weaponId, bool* pbEffectFlag);
    void RemoveGogglesModel();
    void PutOnGoggles();
    void TakeOffGoggles();
    void SetCurrentWeapon(eWeaponType weaponType);
    void SetCurrentWeapon(int weaponSlot);
    int32 GiveWeapon(eWeaponType weaponType, uint32 ammoQuantity, bool GenerateOldWeaponPickup);
    void GiveDelayedWeapon(eWeaponType weaponType, uint32 ammo);
    int32 GetWeaponSlot(eWeaponType weaponType);
    void GrantAmmo(eWeaponType weaponType, uint32 ammoQuantity);
    void SetAmmo(eWeaponType weaponType, uint32 ammoQuantity);
    void ClearWeapon(eWeaponType weaponType);
    void ClearWeapons();
    void RemoveWeaponWhenEnteringVehicle(int32 nVehicleType);
    void ReplaceWeaponWhenExitingVehicle();
    void RemoveWeaponForScriptedCutscene();
    void ReplaceWeaponForScriptedCutscene();
    bool DoGunFlash(int32 nDuration, bool bLHand);
    void SetGunFlashAlpha(bool bLHand);
    void ResetGunFlashAlpha();
    int8 GetWeaponSkill();
    int8 GetWeaponSkill(eWeaponType weaponType);
    float GetBikeRidingSkill();
    int32 GetPedState() const
    {
        return m_nPedState;
    }
    void SetPedState(const ePedState pedState);
    void SetLookTimer(uint32 nTime);
    void ClearLook();
    void ClearAimFlag();
    bool CanUseTorsoWhenLooking();
    void SetLookFlag(float fLookHeading, bool isPersistant, bool bOverride);
    void SetLookFlag(CEntity* pLookEntity, bool bIsPersistant, bool bOverride);
    void ClearLookFlag();
    void ClearAll();
    void SetMoveState(eMoveState MoveState);
    void SetMoveAnimSpeed(CAnimBlendAssociation* pAnim);
    void StopNonPartialAnims();
    void RestartNonPartialAnims();
    eMoveState GetMoveState() const
    {
        return m_eMoveState;
    }
    void SetPedType(int32 PedType)
    {
        m_nPedType = PedType;
    }
    int32 GetPedType() const
    {
        return m_nPedType;
    }
    bool GetIsStanding() const
    {
        return m_nPedFlags.bIsStanding;
    }
    bool GetWasStanding() const
    {
        return m_nPedFlags.bWasStanding;
    }
    bool CanBeDeleted();
    bool CanBeDeletedEvenInVehicle();
    bool CanSeeEntity(CEntity* pEntity, float viewAngle);
    bool IsPlayer() const;
    bool IsRemotePlayer() const;
    void SetPedPositionInCar();
    void SetStayInSamePlaceFlag(bool bValue)
    {
        m_nPedFlags.bStayInSamePlace = bValue;
    }
    void SetKindaStayInSamePlaceFlag(bool bValue)
    {
        m_nPedFlags.bKindaStayInSamePlace = bValue;
    }
    void RemoveBodyPart(int32 index, int8 dirn);
    uint8 IsPedHeadAbovePos(float fTestHeight);
    void SetHeadingRate(float fRate)
    {
        m_fHeadingChangeRate = fRate;
    }
    void RestoreHeadingRate();
    static void RestoreHeadingRateCB(CAnimBlendAssociation* pAnim, void* pData);
    void DeadPedMakesTyresBloody();
    void MakeTyresMuddySectorList(CPtrList& list);
    void RemoveWeaponAnims(int32 nWeaponType, float fBlendDelta);
    bool PositionPedOutOfCollision(int nDoor, CVehicle* pVehicle, bool bUseNodes);
    CEntity* AttachPedToEntity(CEntity* pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit, eWeaponType nWeaponType);
    void DettachPedFromEntity();
    CEntity* AttachPedToBike(CEntity* pEnt, CVector vecPos, uint16 nHeading, float fHeadingLimit, float fVerticalLimit, eWeaponType nWeaponType);
    CEntity* GetEntityThatThisPedIsHolding();
    void DropEntityThatThisPedIsHolding(bool deleteObj);
    bool PedCanPickUpPickUp();
    CPlayerPedData* GetPlayerData() const
    {
        return m_pPlayerData;
    }
    CWanted* GetPlayerWanted() const; // defined after the class: needs CPlayerPedData
    bool IsAlive() const;
    void SetDesiredHeading(const float fDesiredHeading)
    {
        m_fDesiredHeading = fDesiredHeading;
    }
    float GetDesireadHeading() const
    {
        return m_fDesiredHeading;
    }
    void SetCurrentHeading(const float fCurrentHeading)
    {
        m_fCurrentHeading = fCurrentHeading;
    }
    float GetCurrentHeading() const
    {
        return m_fCurrentHeading;
    }
    void SetHeadingChangeRate(const float fRate)
    {
        m_fHeadingChangeRate = fRate;
    }
    float GetHeadingChangeRate() const
    {
        return m_fHeadingChangeRate;
    }
    float GetHealth() const
    {
        return m_nHealth;
    }
    void GetBonePosition(rw::V3d& posn, uint32 boneTag, bool bCalledFromCamera);
    void GetTransformedBonePosition(rw::V3d& posn, uint32 boneTag, bool bCalledFromCamera);
    class CTaskSimpleHoldEntity* GetHoldingTask();
    bool CanWeRunAndFireWithWeapon();
    void PlayFootSteps();
    void ProcessBuoyancy();
    void RequestDelayedWeapon();
    void PreRenderAfterTest();
    void PositionAttachedPed();
    bool DoesRenderAndPreRenderThroughVehicle()
    {
        return GetPedState() == PED_DRIVING;
    }
    void SetHeadingDeg(float fDegrees);
    void TeleportTo(const CVector& vecPos);
    void WarpFromVehicle(CVector vecPos);
    void SetSkin(int iSkin);
    void RemoveFromVehicle();
    void PutIntoVehicle(CVehicle* pVehicle, int iSeat);
    // sa-mp's CPed::ExitVehicle (animated leave task)
    void ExitVehicle();
    // sa-mp's CPed::EnterVehicle (animated enter task)
    void EnterVehicle(CVehicle* pVehicle, bool bPassenger);
    bool HasLeaveCarTask();
    // sa-mp's CPed::ExtinguishPedAndVehicleFire
    void ExtinguishPedAndVehicleFire();
    // sa-mp's SetArmedWeapon(weapon, 0) and GiveWeapon
    void SetArmedWeapon(int iWeapon);
    bool GiveAndArmWeapon(int iWeapon, int iAmmo);
    // ApplyAnimation for players and actors; false when refused
    bool ApplyScriptAnimation(const char* szLib, const char* szName, float fDelta, bool bLoop, bool bLockX, bool bLockY, bool bFreeze, int iTime);
    // sa-mp's CPed::IsPassenger: not the driver, or in a train carriage
    bool IsPassenger();
    // in a vehicle with m_pMyVehicle set
    bool IsInVehicle();
    // sa-mp's CPed::GetFloor
    CEntity* GetFloor();
    class CTask* GetTaskAtPriority(int iPriority);
    bool IsInCarTransitionOrGettingUp();
    bool IsDoingJumpTask();
    // surfing on a moving vehicle or object
    void RideOnEntity(CPhysical* pEntity, const CVector& vecOffset);
    CVector GetOffsetFromEntity(CPhysical* pEntity);

    // sa-mp's special actions (PedSpecialActions.cpp)
    // true while a scripted (named) anim runs on the ped
    bool HasNamedAnim();
    int GetStuff();
    void GiveStuff(int iType);
    void DropStuff();
    // disarms; for the local ped plays the drink/smoke anim on fire, true when it did
    bool ApplyStuff(bool bLocal, bool bFire);
    bool IsUrinating();
    void StartUrinating(bool bLocal);
    void StopUrinating();
    bool IsDancing();
    int GetDanceStyle();
    void StartDancing(int iStyle, bool bLocal);
    void StopDancing();
    // local only: dance moves from the stick, sprint picks the alternate set
    void ProcessDancing(const CControllerState& pad);
    bool IsCuffed();
    void SetCuffed(bool bOn);
    bool IsCarrying();
    void SetCarrying(bool bOn);
    // cuffed blocks sprint, carry blocks jump/sprint/crouch (sa-mp clears those pad buttons)
    void BlockInput(CControllerState& pad);
    // remote parachute canopy object
    void ProcessParachuteEvent(const char* szName);
    void CheckParachuteWeapon();
    void DestroyParachute();
    bool HasJetpack();
    void SetJetpack(bool bOn);
    bool UsingCellphone();
    void SetCellphone(bool bOn);
    bool HasHandsUp();
    void SetHandsUp(bool bOn);
    // passenger drive-by as sa-mp's COMMAND_TASK_DRIVE_BY ped -1 -1 0 0 0 300 8 1 20
    bool HasDriveBy();
    bool StartDriveBy();
    void StopDriveBy();
    // sa-mp's ProcessHead: refresh the look direction from the aim front each second, re-issue the
    // "FollowPedSA" look-at every 200ms (iTime is how long each look lasts)
    void ProcessHead(const CVector& vecAimFront, int iTime);
    // as COMMAND_GIVE_MELEE_ATTACK_TO_CHAR ped style 6
    void SetFightingStyle(int iStyle);
    // weapon skill stats 0..10 (pistol .. sniper), as SetPlayerSkillLevel
    void SetWeaponSkillLevel(int iSkill, uint16 wValue);
    // drops everything above, for respawn / ped destruction
    void ResetSpecialState();

    // sa-mp's packed animations (Animation/PedAnims.cpp)
    // low word anim id, bits 16-23 blend delta, bits 24-31 loop/lockx/locky/freeze/time direction
    uint32 GetPackedAnimation();
    void ApplyPackedAnimation(uint32 dwPacked);
    // as sa-mp's CPed::ApplyAnimation (COMMAND_TASK_PLAY_ANIM)
    void ApplyAnimation(const char* szLibrary, const char* szName, float fDelta, bool bLoop, bool bLockX, bool bLockY, bool bFreeze, int iTime);
    void CancelPendingAnimation();
    static void ProcessPendingAnimations();

    // sa-mp's CPed::FireWeapon (Weapons/PedShots.cpp), pData for a remote ped's synced shot, from the left hand for
    // twin weapons' shots from it
    void FireWeapon(const ShotData* pData, bool bLHand);

    // sa-mp's CActor (PedActors.cpp)
    static CPed* CreateScriptActor(int iSkin, const CVector& vecPos, float fRotation);
    static void DestroyScriptActor(CPed* pPed);
    void SetActorProofs(bool bInvulnerable);
    // CActor::SetHealth, kills through COMMAND_EXPLODE_CHAR_HEAD at <= 0
    void SetActorHealth(float fHealth);
    // sa-mp's CPed::Kill: jetpack and fire cleared, then COMMAND_EXPLODE_CHAR_HEAD
    void NetKill();
    // as sa-mp's CActor::SetRotation: only the desired heading, the ped turns to it; outside 0..360 is 0
    void SetActorRotation(float fAngle);
    // COMMAND_CLEAR_CHAR_TASKS_IMMEDIATELY
    void ClearTasksImmediately();
};

bool IsPedPointerValid(CPed* pPed);
bool IsPedPointerValid_NotInWorld(CPed* pPed);

#include "Player.h"

inline CWanted* CPed::GetPlayerWanted() const
{
    return m_pPlayerData ? m_pPlayerData->m_Wanted : NULL;
}
