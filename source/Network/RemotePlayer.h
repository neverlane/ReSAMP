#pragma once

#include "NetGame.h"

class CPed;
class CPlayerPed;
class CVehicle;
class CEntity;
class CPad;

class CRemotePlayer
{
public:
    // the remote player owning pPed, null when none or not connected
    static CRemotePlayer* FindFromPed(CPed* pPed);
    // around CPlayerPed::ProcessControl: a remote player's synced pad and aim, or the local pad's cuffed and carry
    // blocks. true when End must be called
    static bool BeginPedControl(CPlayerPed* pPed);
    static void EndPedControl(CPlayerPed* pPed);
    // around a remote driver's vehicle processing and a remote player's shot: its synced pad without the focus.
    // true when End must be called
    static bool BeginControl(CPed* pPed);
    static void EndControl(CPed* pPed);

    CRemotePlayer();
    ~CRemotePlayer();

    void Process();
    void ResetAllSyncAttributes();

    // incoming sync
    void StoreOnFootFullSyncData(ONFOOT_SYNC_DATA* pData, uint32 dwTime);
    void StoreInCarFullSyncData(INCAR_SYNC_DATA* pData, uint32 dwTime);
    void StorePassengerFullSyncData(PASSENGER_SYNC_DATA* pData);
    void StoreAimSyncData(AIM_SYNC_DATA* pData);
    void StoreTrailerSyncData(TRAILER_SYNC_DATA* pData);
    void StoreUnoccupiedSyncData(UNOCCUPIED_SYNC_DATA* pData);
    void StoreBulletSyncData(BULLET_SYNC_DATA* pData);

    // markers (packet 208)
    void ShowGlobalMarker(short sX, short sY, short sZ);
    void HideGlobalMarker();
    bool GetGlobalMarkerPos(CVector* pPos)
    {
        *pPos = CVector(m_sGlobalMarkerPos[0], m_sGlobalMarkerPos[1], m_sGlobalMarkerPos[2]);
        return m_bShowGlobalMarker;
    }

    // lifetime
    bool Spawn(uint8 byteTeam, int iSkin, CVector* vecPos, float fRotation, uint32 dwColor, uint8 byteFightingStyle);
    void Remove();
    void HandleDeath();
    void PutInCurrentVehicle();
    void EnterVehicle(uint16 wVehicleID, bool bPassenger);
    void ExitVehicle();
    void Say(const char* szText);

    void SetID(uint16 wPlayerID)
    {
        m_wPlayerID = wPlayerID;
    }
    uint16 GetID()
    {
        return m_wPlayerID;
    }
    CPlayerPed* GetPlayerPed()
    {
        return m_pPlayerPed;
    }
    CVehicle* GetVehicle();
    uint16 GetVehicleID()
    {
        return m_VehicleID;
    }

    uint8 GetState()
    {
        return m_byteState;
    }
    void SetState(uint8 byteState);
    bool IsActive()
    {
        return m_pPlayerPed != nullptr && m_byteState != PLAYER_STATE_NONE;
    }
    void SetNPC(bool bNPC)
    {
        m_bIsNPC = bNPC;
    }
    bool IsNPC()
    {
        return m_bIsNPC;
    }
    void SetTeam(uint8 byteTeam)
    {
        m_byteTeam = byteTeam;
    }
    uint8 GetTeam()
    {
        return m_byteTeam;
    }
    void ShowNameTag(bool bShow)
    {
        m_bShowNameTag = bShow;
    }
    bool IsNameTagShown()
    {
        return m_bShowNameTag;
    }
    uint8 GetSpecialAction()
    {
        return m_byteSpecialAction;
    }
    // set by the ApplyAnimation rpc so the synced anim does not stop it
    void SetScriptedAnimation(bool bOn)
    {
        m_bScriptedAnimation = bOn;
    }
    // sa-mp's GetStatus() == 2: no sync for 1.5s (3s standing still or as a passenger), not while getting in or out
    bool IsPaused();
    float GetReportedHealth()
    {
        return m_fReportedHealth;
    }
    float GetReportedArmour()
    {
        return m_fReportedArmour;
    }

    void SetPlayerColor(uint32 dwColor);
    uint32 GetPlayerColorAsRGBA();
    uint32 GetPlayerColorAsARGB();

    float GetDistanceFromLocalPlayer();
    // how far each axis was from the synced position at the last update
    const CVector& GetPositionInaccuracy() const
    {
        return m_vecPositionInaccuracy;
    }

    // called around CPlayerPed::ProcessControl of this ped to swap in our synced pad/aim state
    void ApplyControlState(bool bSwapFocus = true);
    bool IsControlStateApplied() const
    {
        return m_bControlStateApplied;
    }
    void RestoreControlState();

    ONFOOT_SYNC_DATA m_ofSync;
    INCAR_SYNC_DATA m_icSync;
    PASSENGER_SYNC_DATA m_psSync;
    AIM_SYNC_DATA m_aimSync;
    TRAILER_SYNC_DATA m_trSync;

private:
    void UpdateOnFootPositionAndSpeed(CVector* vecPos, CVector* vecMoveSpeed);
    void UpdateOnFootTargetPosition();
    void ClearSyncedKeys();
    void UpdateOnFootRotation();
    void UpdateInCarMatrixAndSpeed(CGameQuaternion* quat, CVector* vecPos, CVector* vecMoveSpeed);
    void UpdateInCarTargetPosition();
    void UpdateVehicleRotation();
    void ApplyVehicleExtras(CVehicle* pVehicle, float fExtra);
    void UpdateTrainDriverMatrixAndSpeed(CVector* vecPos, CVector* vecMoveSpeed, float fSpeed);
    void ProcessSpecialActions(uint8 byteSpecialAction);
    void HandleVehicleEntryExit();
    void HandleAnimations();
    void ArmSyncedWeapon(uint8 byteWeapon);
    CEntity* GetSurfingEntity();
    void ApplySurfingMatrix(CEntity* pEntity);

    uint16 m_wPlayerID;
    CPlayerPed* m_pPlayerPed;
    int m_iGameSlot; // CWorld::Players slot, 2..209
    CVehicle* m_pCurrentVehicle;
    uint16 m_VehicleID;
    uint8 m_byteState;
    uint8 m_byteUpdateFromNetwork;
    uint8 m_byteSeatID;
    uint8 m_byteTeam;
    uint8 m_byteSpecialAction;
    bool m_bIsNPC;
    bool m_bShowNameTag;
    bool m_bPassengerDriveByMode;
    bool m_bJetpack;
    uint32 m_dwAppliedAnimation;
    bool m_bScriptedAnimation;
    float m_fReportedHealth;
    float m_fReportedArmour;
    uint32 m_dwLastRecvTick;
    uint32 m_dwLastNetworkTimestamp;
    uint32 m_dwLastHeadUpdate;
    uint32 m_dwWaitForEntryExitAnims;
    uint32 m_dwPlayerColor;
    uint8 m_byteStatus;   // sa-mp's status, 2 paused
    bool m_bRemovedForRC; // the ped is out of the world while driving an rc vehicle
    bool m_bShotLHand;    // twin weapons' synced shots take turns between the hands, the last from the left

    CVector m_vecOnFootTargetPos;
    CVector m_vecOnFootTargetSpeed;
    CVector m_vecInCarTargetPos;
    CVector m_vecInCarTargetSpeed;
    CGameQuaternion m_InCarQuaternion;
    CVector m_vecPositionInaccuracy;

    // radar marker for streamed out players
    bool m_bShowGlobalMarker;
    short m_sGlobalMarkerPos[3];
    int m_iGlobalMarker;
    int m_iArrowMarker = -1;

    // saved local state while ApplyControlState is in effect
    uint8 m_SavedPad[0x150];
    bool m_bControlStateApplied;
    unsigned char m_SavedPlayerInFocus;
};
