#pragma once

#include "../Collision/ColModel.h"
#include "../Core/_types.h"
#include "../ModelInfo/PedModelInfo.h"
#include "WeaponInfo.h"

class CVector2D;
class CColModel;
class CEntity;
class FxSystem_c;
class CPed;
class CColPoint;
class CVehicle;
class CMatrix;

enum eWeaponState
{
    WEAPONSTATE_READY,
    WEAPONSTATE_FIRING,
    WEAPONSTATE_RELOADING,
    WEAPONSTATE_OUT_OF_AMMO,
    WEAPONSTATE_MELEE_MADECONTACT,
};

// a weapon's ammo: the most it holds, and a ped's stock from which on its shots don't use it up (the player's still do)
#define WEAPON_MAX_AMMO 99999
#define WEAPON_UNLIMITED_AMMO 25000
// the times between shots, in milliseconds, that aren't the weapon info's: the camera's, and a weapon fired from a car
#define WEAPON_CAMERA_FIRE_TIME 1100
#define WEAPON_CAR_FIRE_TIME 1000
#define MAX_NUM_PELLETS 15            // the most pellets a shotgun's shot fires (SHOTGUN_NUM_PELLETS): the pellet test's spheres and FireInstantHit's ratios
// what a bullet does: a player's point-blank shot (under a metre, from anything but a shotgun) to a ped, and to an
// object, the smash damage (times its smash multiplier, for gun break mode 2) if a gun breaks it, else the hit damage
#define WEAPON_POINT_BLANK_DAMAGE 150
#define WEAPON_SMASH_DAMAGE 151.0f
#define WEAPON_OBJECT_HIT_DAMAGE 50.0f
// the entities the doom, tank and drive-by aimings look through, per FindObjectsInRange (the doom aimings ask it for
// one fewer than their arrays hold)
#define MAX_AUTO_AIM_TARGETS 16
#define WEAPON_ROCKET_MIN_TARGET_DIST 8.0f            // a ped's rocket launcher holds its fire at a target closer than this (the player's doesn't)
// the heat-seeking rocket launcher: the aiming tolerance its target picks use, and how long (milliseconds) the player
// holds fire on one target before it locks on
#define HEATSEEK_TARGET_TOLERANCE 1.2f
#define HEATSEEK_LOCK_ON_TIME 1500
#define SNIPER_BULLET_SPEED 16.0f
#define DRIVEBY_FIRE_TIME 70            // a drive-by's time between shots, in milliseconds
// CVehicle's fixed machine guns: the rounds in a clip, the reload and the time between shots in milliseconds, and each
// round's damage and range
#define FIXED_MACHINE_GUN_CLIP 20
#define FIXED_MACHINE_GUN_RELOAD_TIME 1400
#define FIXED_MACHINE_GUN_FIRE_TIME 150
#define FIXED_MACHINE_GUN_DAMAGE 15
#define FIXED_MACHINE_GUN_RANGE 60.0f

class CWeapon
{
public:
    eWeaponType m_eWeaponType;
    eWeaponState m_eState;
    int32 m_nAmmoInClip;
    int32 m_nAmmoTotal;
    uint32 m_nTimer;
    bool m_bFirstPersonWeaponModeSelected;
    bool m_bDontPlaceInHand;
    FxSystem_c* m_pWeaponFxSys;
    CWeapon()
    {
        SetFirstPersonWeaponMode(false);
        m_bDontPlaceInHand = false;
        m_pWeaponFxSys = NULL;
    }
    CWeapon(eWeaponType, int32);
    ~CWeapon() {}
    void SetFirstPersonWeaponMode(bool OnOrOff)
    {
        m_bFirstPersonWeaponModeSelected = OnOrOff;
    }
    static bool ms_bTakePhoto;
    static CColModel ms_PelletTestCol;
    static constexpr float ms_fExtinguisherAimAngle = -0.34906587f;
    void Initialise(eWeaponType WeaponType, int32 nAmmoTotal, CPed* pOwnerPed);
    void Shutdown();
    void Reload(CPed* pOwnerPed);
    bool IsTypeMelee() const;
    bool HasWeaponAmmoToBeUsed();
    void StopWeaponEffect();
    void DoWeaponEffect(CVector shotOrigin, CVector shotVector);
    static float TargetWeaponRangeMultiplier(CEntity* pTarget, CEntity* pOwner);
    void DoBulletImpact(CEntity* pEntity, CEntity* pHitEntity, CVector* pShotOrigin, CVector* pShotTarget, CColPoint* pColPoint, int nIncrementalHit);
    void FireInstantHitFromCar2(CVector vecShotOrigin, CVector vecShotTarget, CVehicle* pVehicle, CEntity* pShotOwner);
    bool FireFromCar(CVehicle* pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes);
    // returns whether it fired (FireFromCar tests it)
    bool FireInstantHitFromCar(CVehicle* pVehicle, bool LeftIsTrue_FalseIsRight, bool RightIsTrue_ForceForBikes);
    static bool ProcessLineOfSight(const CVector& vecShotOrigin, const CVector& vecShotVector, CColPoint& colPoint, CEntity*& pHitEntity, eWeaponType WeaponType, CEntity* pOwner,
                                   bool bCheckBuildings, bool bCheckVehicles, bool bCheckPeds, bool bCheckObjects, bool bCheckDummies, bool bSeeThroughStuff,
                                   bool bIgnoreSomeObjectsForCamera);
    static bool WeaponGroupSharesAmmo(int32 nSlot)
    {
        return nSlot == WEAPONSLOT_TYPE_SHOTGUN || nSlot == WEAPONSLOT_TYPE_SMG || nSlot == WEAPONSLOT_TYPE_RIFLE;
    }
    void Update(CPed* pOwnerPed);
    bool Fire(CEntity* pEntity, CVector* pStartPosn, CVector* pBarrelPosn, CEntity* pTargetEnt, CVector* pTargetPosn, CVector* pAltPosn);
    eWeaponType GetWeaponType() const
    {
        return m_eWeaponType;
    }
    eWeaponState GetWeaponState()
    {
        return m_eState;
    }
    void SetWeaponAmmoInClip(int32 nAmmoInClip)
    {
        m_nAmmoInClip = nAmmoInClip;
    }
    int32 GetWeaponAmmoInClip()
    {
        return m_nAmmoInClip;
    }
    void SetWeaponAmmoTotal(int32 nAmmoTotal)
    {
        m_nAmmoTotal = nAmmoTotal;
    }
    int32 GetWeaponAmmoTotal()
    {
        return m_nAmmoTotal;
    }
    bool GetFirstPersonWeaponMode()
    {
        return m_bFirstPersonWeaponModeSelected;
    }
    static void InitialiseWeapons();
    static void ShutdownWeapons();
    static void UpdateWeapons();
    static bool GenerateDamageEvent(CPed* pHitPed, CEntity* pEntity, eWeaponType WeaponType, int32 WeaponDamage, ePedPieceTypes PieceType, int32 dir);
    void AddGunshell(CEntity* pEntity, const CVector& posGunshell, const CVector2D& dirGunshell, float fGunshellSize);
    static void DoTankDoomAiming(CEntity* pTankEntity, CEntity* pDriverEntity, CVector* pShotOrigin, CVector* pShotTarget);
    bool FireProjectile(CEntity* pEntity, CVector* pPosn, CEntity* pTargetEnt, CVector* pTargetPosn, float fThrowForce);
    bool FireInstantHit(CEntity* pEntity, CVector* pStartPosn, CVector* pBarrelPosn, CEntity* pTargetEnt, CVector* pTargetPosn, CVector* pAltPosn, bool bCrossHairGun,
                        bool bCreateGunFx);
    static CEntity* PickTargetForHeatSeekingMissile(CVector Origin, CVector AimingVector, float Tolerance, CEntity* pException, bool bPlanesPriority,
                                                    CEntity* pPreferredExistingTarget);
    static float EvaluateTargetForHeatSeekingMissile(CEntity* pPotentialTarget, CVector& vOrigin, CVector& vAimingVector, float fTolerance, bool bPlanesPriority,
                                                     CEntity* pPreferredExistingTarget);
    static void CheckForShootingVehicleOccupant(CEntity** ppHitEntity, CColPoint* pColPoint, eWeaponType nWeaponType, const CVector& vecShotStart, const CVector& vecShotEnd);
    // bShotDue false draws the effect without a shot, so shots come at the 30 fps rate
    bool FireAreaEffect(CEntity* pEntity, CVector* pPosn, CEntity* pTargetEnt, CVector* pTargetPosn, bool bShotDue = true);
    void SetUpPelletCol(int nNumPellets, CEntity* pEntity, CEntity* pHitEntity, CVector& vecStart, CColPoint& colPoint, CMatrix& testMat);
    bool TakePhotograph(CEntity* pEntity, CVector* cameraPos);
    bool FireSniper(CPed* pEntity, CEntity* pTargetEnt, CVector* pTargetPosn);
    bool FireM16_1stPerson(CPed* pEntity);
    static void DoDoomAiming(CEntity* pEntity, CVector* pShotOrigin, CVector* pShotTarget);
    static void DoDriveByAutoAiming(CEntity* pEntity, CVehicle* pVehicle, CVector* pShotOrigin, CVector* pShotTarget, bool bDoVehicles);
};

void FireOneInstantHitRound(CVector* pStartCoors, CVector* pEndCoors, int32 Damage);
