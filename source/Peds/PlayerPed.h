#pragma once

#include "Ped.h"
#include "Player.h"
#include "Wanted.h"

class CColPoint;
class CEventDamage;
class CPad;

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
    CPlayerPed(int32 nPlayerInfoIndex);
    virtual ~CPlayerPed();
    virtual void ProcessControl();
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
};
