#pragma once

#include "Input/Pad.h"
#include "Ped.h"
#include "Player.h"
#include "PlayerAim.h"
#include "Wanted.h"

class CColPoint;
class CEventDamage;

enum eSprintType
{
    SPRINT_ON_FOOT,
    SPRINT_ON_BMX,
    SPRINT_ON_WATER,
    SPRINT_UNDER_WATER,
};

class CPlayerPed : public CPed
{
public:
    void SetDisablePlayerSprint(bool bSprintFlag)
    {
        m_pPlayerData->m_bPlayerSprintDisabled = bSprintFlag;
    }
    static bool bHasDisplayedPlayerQuitEnterCarHelpText;
    CPed* m_pMouseLockOnRecruitPed;
    int m_iMouseLockOnRecruitTimer;
    virtual ~CPlayerPed();
    virtual void SetMoveAnim() {}
    static void SetupPlayerPed(int32 nPlayerNum);
    static void RemovePlayerPed(int32 nPlayerNum);
    static void DeactivatePlayerPed(int32 nPlayerNum);
    static void ReactivatePlayerPed(int32 nPlayerNum);
    void SetInitialState();
    bool IsHidden() const;
    void MakeChangesForNewWeapon(int weaponSlot);
    void Clear3rdPersonMouseTarget();
    CPlayerInfo* GetPlayerInfoForThisPlayerPed();
    void DoStuffToGoOnFire();
    void AnnoyPlayerPed(bool bUsingVees);
    void ClearAdrenaline();
    bool HandleSprintEnergy(bool bSprint, float fRate);
    float ControlButtonSprint(eSprintType nSprintType);
    float GetButtonSprintResults(eSprintType nSprintType);
    void ResetPlayerBreath();
    void HandlePlayerBreath(bool bUnderwater, float fRate);
    void SetRealMoveAnim();
    void SetPlayerMoveBlendRatio(CVector* pvecTarget);
    void ReApplyMoveAnims();
    void ProcessAnimGroups();
    void ProcessWeaponSwitch(CPad* pPad);
    void ProcessChosenWeapon();            // puts the weapon in the hands once it's chosen and nothing is fired or reloaded
    void ProcessMinigun(CPad* pPad);
    void ProcessWaterCover();
    bool DoesPlayerWantNewWeapon(eWeaponType newWeapon, bool bInCar);
    float GetWeaponRadiusOnScreen();
    void Compute3rdPersonMouseTarget(bool bUseCrosshair);
    void DrawTriangleForMouseRecruitPed() const;
    void ResetSprintEnergy();
    CPad* GetPadFromPlayer();
    bool CanPlayerStartMission();
    void MakeChangesForNewWeapon(eWeaponType NewWeaponType);
    void ClearWeaponTarget();
    void SetPlayerCanBeDamaged(bool DmgeFlag)
    {
        m_pPlayerData->bCanBeDamaged = DmgeFlag;
    }

protected:
    CPlayerPed(int32 nPlayerInfoIndex);
};

// ours, in CWorld::Players' first slot: moved by the pad and seen by the camera
class CLocalPlayerPed : public CPlayerPed
{
public:
    CLocalPlayerPed(int32 nPlayerInfoIndex);
    virtual void ProcessControl();
};

// another client's, moved by its sync, or one that is only shown (CModelPreview's)
class CRemotePlayerPed : public CPlayerPed
{
public:
    // its synced keys and aim (CRemotePlayer::UpdatePedControl)
    CPad m_Pad;
    SPlayerAim m_aim;
    bool m_bTired;            // it holds sprint and only runs

    CRemotePlayerPed(int32 nPlayerInfoIndex);
    virtual void ProcessControl();
};
